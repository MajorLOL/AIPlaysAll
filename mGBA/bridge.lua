-- MgbaLink v1 bridge for mGBA 0.10.5.
--
-- Load it by hand once per mGBA launch: Tools > Scripting, then File > Load script.
-- It listens on 127.0.0.1 (first free port from CONFIG.port) and speaks the line protocol in
-- mGBA/PROTOCOL.md to one client. From dayfine's fork of Pokemon Automation (MIT),
-- https://github.com/dayfine/Arduino-Source/tree/agents/lab/mgba, design: docs/design/Lab-mGBA-Console.md there.
--
-- Only the mGBA 0.10 scripting API is used: socket.bind/listen/accept/receive/send/poll,
-- callbacks:add("frame"/"keysRead"), emu:currentFrame/getKeys/setKeys/getGameCode/screenshot/
-- saveStateFile/loadStateFile/reset/readRange/read8, console:log/warn/error.

local CONFIG = {
    host = "127.0.0.1",
    port = 47801,       -- first port tried; the next CONFIG.port_tries - 1 ports are tried after it
    port_tries = 10,
    mode = "paced",     -- "paced": stall in the frame callback at the GRANT frame; "free": ignore GRANT
    frame_path = nil,   -- FRAME screenshot file; nil = the one the program asks for, or else
                        -- mgba-bridge-<port>.png in the folder of TMPDIR, TEMP or TMP
    stall_limit_s = 30, -- a stall longer than this drops the grant and runs free (0 = no limit)
    clock = nil,        -- seconds clock for the stall limit; nil = os.time
}
-- A caller (the Lua tests) may preset MGBA_BRIDGE_CONFIG before loading this file.
if type(MGBA_BRIDGE_CONFIG) == "table" then
    for k, v in pairs(MGBA_BRIDGE_CONFIG) do
        CONFIG[k] = v
    end
end

local PROTOCOL_VERSION = "1"
local BRIDGE_VERSION = "bridge-0.4"  -- 0.2: READ; 0.3: FRAME <path>; 0.4: READ of a bank of a Game Boy game (AIPlaysAll)
local STATE_FLAGS = 31          -- C.SAVESTATE.ALL; includes SAVEDATA (the load default 29 does not)
local KEY_MASK_MAX = 0x3FF      -- 10 GBA keys
local MAX_LINE = 4096
local SCREEN_W, SCREEN_H = 240, 160
local READ_MAX = 1024           -- READ: bytes per command (the reply is 2 hex digits a byte, under 4096)
local SEND_MAX_ATTEMPTS = 100   -- cap retries on AGAIN/partial sends so a wedged peer cannot hang the emulator

local server = nil
local port = nil
local client = nil
local inbuf = ""
local grant = nil       -- paced mode: stall while currentFrame() >= grant; nil = run free
local stall_from = nil  -- when the stall began, or the last GRANT in it came (a client that thinks says "GRANT 0" again)
local pending = {}      -- queued KEYS, sorted by frame: { frame = F, mask = M }
local held = nil        -- mask the bridge holds; nil = leave the keys to mGBA's own input
local applied_frame, applied_mask = nil, nil -- last time the held mask changed
local read_frame, read_keys = nil, nil       -- frame and getKeys() at the last keysRead
local picture = nil     -- the file of the last FRAME

local function log(msg)
    console:log("[mgba-link] " .. msg)
end

local function warn(msg)
    console:warn("[mgba-link] " .. msg)
end

local function now_s()
    if CONFIG.clock then
        return CONFIG.clock()
    end
    if os and os.time then
        return os.time()
    end
    return nil
end

-- AIPlaysAll: Windows has no TMPDIR and normally no /tmp, but TEMP and TMP.
local function temp_folder()
    for _, name in ipairs({ "TMPDIR", "TEMP", "TMP" }) do
        local dir = os and os.getenv and os.getenv(name)
        if dir and dir ~= "" then
            return (dir:gsub("[/\\]+$", ""))
        end
    end
    return "/tmp"
end

-- "asked": the file the program sent with FRAME; nil or "" when it sent none (older programs).
-- Only a .png: FRAME writes over the file, and other programs on this computer can connect too.
local function frame_path(asked)
    if CONFIG.frame_path then
        return CONFIG.frame_path
    end
    if asked and asked:lower():find("%.png$") then
        return asked
    end
    return temp_folder() .. "/mgba-bridge-" .. tostring(port) .. ".png"
end

-- AIPlaysAll: emu:screenshot() does not say that it could not write the file. A name with other
-- letters than ASCII counts as there: on Windows mGBA takes it as UTF-8 and io.open does not, so
-- only the program can tell.
local function picture_is_there(path)
    if not (io and io.open) or path:find("[\128-\255]") then
        return true
    end
    local file = io.open(path, "rb")
    if file == nil then
        return false
    end
    file:close()
    return true
end

local function close_socket(sock)
    pcall(function() sock:close() end)
end

local function opt(v)
    if v == nil then
        return "-"
    end
    return tostring(v)
end

local function release_keys()
    pending = {}
    if held ~= nil and emu then
        emu:setKeys(0)
    end
    held = nil
end

local function drop_client(reason)
    if client == nil then
        return
    end
    log("client disconnected (" .. reason .. "); keys released, running free")
    close_socket(client)
    client = nil
    inbuf = ""
    grant = nil
    release_keys()
end

local function send_line(line)
    if client == nil then
        return
    end
    local data = line .. "\n"
    local from = 1
    for _ = 1, SEND_MAX_ATTEMPTS do
        local last, err = client:send(data, from)
        if last == nil then
            if err ~= socket.ERRORS.AGAIN then
                drop_client("send error " .. tostring(err))
                return
            end
        else
            if last >= #data then
                return
            end
            from = last + 1
        end
    end
    drop_client("send stalled")
end

-- Applies every queued KEYS whose frame has come, in frame order; the last one wins.
local function apply_due(cur)
    while pending[1] ~= nil and pending[1].frame <= cur do
        local e = table.remove(pending, 1)
        if e.mask ~= held then
            applied_frame, applied_mask = cur, e.mask
        end
        held = e.mask
    end
end

local function queue_keys(frame, mask)
    local i = #pending + 1
    while i > 1 and pending[i - 1].frame > frame do
        i = i - 1
    end
    table.insert(pending, i, { frame = frame, mask = mask })
end

local function game_code()
    local code = emu:getGameCode() or ""
    code = code:gsub("^AGB%-", "")
    if code == "" then
        return "????"
    end
    return code
end

local function to_int(s)
    if s == nil or not s:match("^%d+$") then
        return nil
    end
    return math.tointeger(tonumber(s))
end

local handlers = {}

function handlers.HELLO(args)
    if args[1] ~= PROTOCOL_VERSION then
        return "ERR version " .. PROTOCOL_VERSION
    end
    return "OK " .. PROTOCOL_VERSION .. " " .. game_code() .. " " .. BRIDGE_VERSION .. " " .. CONFIG.mode
end

function handlers.GRANT(args)
    local f = to_int(args[1])
    if f == nil then
        return "ERR usage GRANT <frame>"
    end
    if CONFIG.mode == "paced" then
        grant = f
        stall_from = now_s()
    end
    return "OK " .. emu:currentFrame()
end

function handlers.KEYS(args)
    local f, mask = to_int(args[1]), to_int(args[2])
    if f == nil or mask == nil or mask > KEY_MASK_MAX then
        return "ERR usage KEYS <frame> <mask 0..1023>"
    end
    local cur = emu:currentFrame()
    queue_keys(f, mask)
    if f < cur then
        apply_due(cur)
        emu:setKeys(held)
        return "LATE " .. (cur - f)
    end
    return "OK"
end

function handlers.FRAME(_, line)
    local path = frame_path(line:match("^%u+%s+(.-)%s*$"))
    if path ~= picture then
        -- An old file there must not pass for this picture.
        if os and os.remove then
            os.remove(path)
        end
        picture = path
    end
    emu:screenshot(path)
    if not picture_is_there(path) then
        return "ERR cannot write the picture to " .. path
    end
    return "FRAME " .. emu:currentFrame() .. " " .. SCREEN_W .. " " .. SCREEN_H .. " " .. path
end

local function state_file(line, cmd)
    local file = line:match("^%u+%s+(.-)%s*$")
    if file == nil or file == "" then
        return nil, "ERR usage " .. cmd .. " <file>"
    end
    return file, nil
end

function handlers.SAVE(_, line)
    local file, err = state_file(line, "SAVE")
    if file == nil then
        return err
    end
    if not emu:saveStateFile(file, STATE_FLAGS) then
        return "ERR save failed"
    end
    return "OK " .. emu:currentFrame()
end

function handlers.LOAD(_, line)
    local file, err = state_file(line, "LOAD")
    if file == nil then
        return err
    end
    if not emu:loadStateFile(file, STATE_FLAGS) then
        return "ERR load failed"
    end
    pending = {}
    local cur = emu:currentFrame()
    if grant ~= nil then
        grant = cur -- hold at the loaded frame until the client grants again
    end
    return "OK " .. cur
end

function handlers.RESET(_)
    pending = {}
    emu:reset()
    if grant ~= nil then
        grant = emu:currentFrame()
    end
    return "OK"
end

-- AIPlaysAll: reads memory of the GBA without changing it (the game's RAM, for what the program
-- knows of the game: the team, the Pokedex). Only reads; nothing is ever written.
local function parse_number(s)
    if s == nil then
        return nil
    end
    if s:match("^0[xX]%x+$") then
        return math.tointeger(tonumber(s:sub(3), 16))
    end
    return to_int(s)
end

local function is_game_boy()
    local ok, platform = pcall(function() return emu:platform() end)
    return ok and platform == 1  -- C.PLATFORM.GB
end

-- A Game Boy game has parts with banks. The number of a bank and one, in the high 16 bits of the
-- address, reads that bank, whichever is in: of the ROM (0x4000-0x7FFF), the save RAM (0xA000-0xBFFF)
-- or the work RAM (0xD000-0xDFFF). mGBA has each part as one long piece. nil: there is no such bank.
local BANKED = {
    { from = 0x4000, to = 0x7FFF, size = 0x4000, domain = "cart0" },
    { from = 0xA000, to = 0xBFFF, size = 0x2000, domain = "sram" },
    { from = 0xD000, to = 0xDFFF, size = 0x1000, domain = "wram" },
}
local function read_bank(bank, address, length)
    for _, part in ipairs(BANKED) do
        if address >= part.from and address + length - 1 <= part.to then
            local domain = emu.memory and emu.memory[part.domain]
            local ok, data = pcall(function()
                return domain:readRange(bank * part.size + (address - part.from), length)
            end)
            if ok and type(data) == "string" and #data == length then
                return data
            end
            return nil
        end
    end
    return nil
end

local function read_bytes(address, length)
    if address > 0xFFFF and is_game_boy() then
        return read_bank((address >> 16) - 1, address & 0xFFFF, length)
    end
    if emu.readRange then
        local ok, data = pcall(function() return emu:readRange(address, length) end)
        if ok and type(data) == "string" and #data == length then
            return data
        end
    end
    local parts = {}
    for i = 0, length - 1 do
        parts[#parts + 1] = string.char(emu:read8(address + i) & 0xFF)
    end
    return table.concat(parts)
end

function handlers.READ(args)
    local address, length = parse_number(args[1]), to_int(args[2])
    if address == nil or length == nil or length < 1 or length > READ_MAX or address + length > 0x100000000 then
        return "ERR usage READ <address> <length 1.." .. READ_MAX .. ">"
    end
    local data = read_bytes(address, length)
    if data == nil then
        return "ERR no such bank"
    end
    return "OK " .. (data:gsub(".", function(c) return string.format("%02X", c:byte()) end))
end

-- Clean goodbye: the bridge replies, then releases keys and grant and closes the connection.
function handlers.BYE(_)
    return "OK BYE"
end

-- Diagnostic for the smoke client and tests; the app does not depend on it.
function handlers.STATUS(_)
    return "OK frame=" .. emu:currentFrame()
        .. " keys=" .. emu:getKeys()
        .. " read_frame=" .. opt(read_frame)
        .. " read_keys=" .. opt(read_keys)
        .. " applied_frame=" .. opt(applied_frame)
        .. " applied_mask=" .. opt(applied_mask)
        .. " grant=" .. opt(grant)
        .. " mode=" .. CONFIG.mode
end

local function handle_line(line)
    local args = {}
    for word in line:gmatch("%S+") do
        args[#args + 1] = word
    end
    if #args == 0 then
        return nil
    end
    local cmd = table.remove(args, 1)
    local handler = handlers[cmd]
    if handler == nil then
        return "ERR unknown " .. cmd
    end
    if not emu then
        return "ERR no-game"
    end
    local ok, reply = pcall(handler, args, line)
    if not ok then
        return "ERR internal " .. tostring(reply):gsub("[\r\n]", " ")
    end
    return reply
end

-- Runs only when the socket is readable (mGBA's poll checks select(0) first). A readable socket
-- that yields no bytes on the first read has been closed by the peer: 0.10.5's receive() then
-- returns nil plus a stale error (often AGAIN) rather than "disconnected", so the first empty read
-- counts as end of stream.
local function on_client_received()
    local first = true
    while client ~= nil do
        local data, err = client:receive(MAX_LINE)
        if data == nil or data == "" then
            if first or (err ~= nil and err ~= socket.ERRORS.AGAIN) then
                drop_client("end of stream (" .. tostring(err) .. ")")
            end
            break
        end
        first = false
        inbuf = inbuf .. data
        while client ~= nil do
            local nl = inbuf:find("\n", 1, true)
            if nl == nil then
                break
            end
            local line = inbuf:sub(1, nl - 1):gsub("\r$", "")
            inbuf = inbuf:sub(nl + 1)
            local reply = handle_line(line)
            if reply ~= nil then
                send_line(reply)
            end
            if reply == "OK BYE" then
                drop_client("BYE")
            end
        end
        if #inbuf > MAX_LINE then
            drop_client("line too long")
        end
    end
end

local function on_accept()
    local sock, err = server:accept()
    if sock == nil then
        warn("accept failed: " .. tostring(err))
        return
    end
    if client ~= nil then
        sock:send("ERR busy\n")
        close_socket(sock)
        warn("refused a second client")
        return
    end
    client = sock
    inbuf = ""
    client:add("received", on_client_received)
    client:add("error", function() drop_client("socket error") end)
    log("client connected")
end

local function on_keys_read()
    if client == nil or not emu then
        return
    end
    local cur = emu:currentFrame()
    apply_due(cur)
    if held ~= nil then
        emu:setKeys(held)
    end
    read_frame, read_keys = cur, emu:getKeys()
end

-- Blocks up to 1 ms for data on the client, through the native socket's select() that 0.10.5's
-- own hasdata() uses (with timeout 0). Without it the stall loop below busy-polls.
local function wait_readable(sock)
    local ok, native = pcall(rawget, sock, "_s")
    if ok and native ~= nil then
        pcall(function() native:select(1) end)
    end
end

-- Paced mode: hold the emulator in its frame callback until the client grants a later frame.
-- The loop waits on the client socket 1 ms at a time; a GRANT past the current frame, the stall
-- limit or a disconnect ends it.
local function on_frame()
    if CONFIG.mode ~= "paced" or grant == nil or client == nil or not emu then
        return
    end
    if emu:currentFrame() < grant then
        return
    end
    stall_from = now_s()
    while client ~= nil and grant ~= nil and emu:currentFrame() >= grant do
        wait_readable(client)
        if server ~= nil then
            server:poll()
        end
        if client ~= nil then
            client:poll()
        end
        if CONFIG.stall_limit_s > 0 and stall_from ~= nil and now_s() - stall_from > CONFIG.stall_limit_s then
            warn("no GRANT for " .. CONFIG.stall_limit_s .. " s; dropping the grant and running free")
            grant = nil
        end
    end
end

local function start()
    for p = CONFIG.port, CONFIG.port + CONFIG.port_tries - 1 do
        local sock, err = socket.bind(CONFIG.host, p)
        if sock ~= nil then
            local _, lerr = sock:listen(1)
            if lerr == nil then
                server, port = sock, p
                break
            end
            close_socket(sock)
            err = lerr
        end
        if err ~= socket.ERRORS.ADDRESS_IN_USE then
            console:error("[mgba-link] cannot listen on " .. CONFIG.host .. ":" .. p .. ": " .. tostring(err))
            return
        end
    end
    if server == nil then
        console:error("[mgba-link] no free port in " .. CONFIG.port .. ".." .. (CONFIG.port + CONFIG.port_tries - 1))
        return
    end
    server:add("received", on_accept)
    callbacks:add("keysRead", on_keys_read)
    callbacks:add("frame", on_frame)
    log("MgbaLink v" .. PROTOCOL_VERSION .. " " .. BRIDGE_VERSION .. " listening on "
        .. CONFIG.host .. ":" .. port .. " (mode " .. CONFIG.mode .. ")")
end

start()
