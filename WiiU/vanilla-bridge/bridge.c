// SPDX-License-Identifier: GPL-2.0-only
// aiplaysall-wiiu-bridge
//
// Runs on a Raspberry Pi (or another Linux machine) next to vanilla-pipe and
// acts as the Wii U GamePad for AIPlaysAll:
//
//   AIPlaysAll (Windows) --TCP commands--> bridge --libvanilla--> vanilla-pipe --5 GHz Wi-Fi--> Wii U
//   AIPlaysAll (Windows) <--JPEG pictures-- bridge <--------------------------------------------- Wii U
//
// Command port (default 51200): one ASCII command per line, see README.md.
// Video port   (default 51201): raw Annex-B H.264 of the GamePad screen
//                               (854x480). Each client starts at a keyframe.
// HTTP port    (default 51202): GET /v1/video gives the GamePad screen as JPEG
//                               pictures (multipart/x-mixed-replace, boundary
//                               "frame"), the same stream as the agent of
//                               AIPlaysAll's Mobile/, so AIPlaysAll reads it the
//                               same way. Decoded by an ffmpeg child process.
//
// Token: when the Pi has a token (~/.aiplaysall-agent/token, or another file
// with --token-file), every port asks for it: "AUTH <token>" as the first line on
// the command port and on the H.264 port, "Authorization: Bearer <token>" for
// /v1/video. Without a token the bridge listens on 127.0.0.1 only, unless
// --bind says otherwise.
//
// TLS (bridge 3): every port also has an encrypted twin, 10 higher (51210,
// 51211, 51212; --tls-offset), with a key and a self-signed certificate made
// the first time next to the token (tls-key.pem, tls-cert.pem, by openssl;
// the agent of Mobile/agent uses the same files).
// AIPlaysAll pins that certificate: "GET /v1/pin?nonce=<hex>" as the first
// line on any plain port answers with the TLS port, the certificate's
// SHA-256 and HMAC-SHA256(token, "aiplaysall-pin:" + nonce + ":" +
// fingerprint), the same as the agent's /v1/pin. A TLS connection is
// decrypted in a thread of its own and passed on to the plain port on this
// Pi, so the commands, the token and the pictures work as before.
//
// This program links Vanilla's library, which is GPL-2.0, so this program is
// GPL-2.0 as well. AIPlaysAll only talks to it over sockets.

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <vanilla.h>

#define MAX_CLIENTS 8
#define LINE_MAX_LEN 256
// In the HELLO line. 2: STATUS says "connecting" until the first picture,
// and gives REGION, FRAMES and LAST_ERROR after STATE and CONSOLE.
// 3: TLS twins of the ports and "GET /v1/pin" (see the top).
#define BRIDGE_VERSION 3

enum BridgeState { STATE_IDLE, STATE_SYNCING, STATE_CONNECTED };

typedef struct {
    int fd;
    char buf[LINE_MAX_LEN];
    size_t len;
    int authed;         // sent the token (or none is needed)
} cmd_client_t;

typedef struct {
    int fd;
    int waiting_for_idr;
    int authed;         // sent "AUTH <token>" (or none is needed); gets no video before
    char buf[LINE_MAX_LEN];
    size_t len;
} video_client_t;

typedef struct {
    int fd;
    char buf[1024];
    size_t len;
    int streaming;      // answered with the multipart header, gets pictures
} http_client_t;

static char token[129] = "";    // empty: no token is asked for

static cmd_client_t cmd_clients[MAX_CLIENTS];
static video_client_t video_clients[MAX_CLIENTS];
static http_client_t http_clients[MAX_CLIENTS];
static int jpeg_fps = 10;
static int jpeg_quality = 5;  // ffmpeg -q:v, 2 (best) to 31
static int state = STATE_IDLE;
static int got_first_frame = 0;
static int verbose = 0;
static int region_id = VANILLA_REGION_EUROPE;
static int last_error = 0;           // the last EVENT ERROR code (0: none yet)
static unsigned long frames_since_connect = 0;  // video frames from the Wii U
static unsigned long jpegs_sent = 0;            // JPEG pictures sent to viewers
static double connect_started = 0;   // when CONNECT was sent (seconds)
// For the log line every 30 seconds while connected.
static unsigned long stats_frames = 0, stats_jpegs = 0;
static double stats_since = 0;
static char console_path[512];
static volatile sig_atomic_t quit_requested = 0;
// --test-h264: plays a file of raw H.264 as if it came from the Wii U, to try
// the picture path (ffmpeg, HTTP) without a console.
static FILE *test_h264 = NULL;

// ---------------------------------------------------------------------------
// Names

typedef struct { const char *name; int id; } name_map_t;

static const name_map_t BUTTONS[] = {
    {"A", VANILLA_BTN_A}, {"B", VANILLA_BTN_B}, {"X", VANILLA_BTN_X}, {"Y", VANILLA_BTN_Y},
    {"L", VANILLA_BTN_L}, {"R", VANILLA_BTN_R}, {"ZL", VANILLA_BTN_ZL}, {"ZR", VANILLA_BTN_ZR},
    {"MINUS", VANILLA_BTN_MINUS}, {"PLUS", VANILLA_BTN_PLUS}, {"HOME", VANILLA_BTN_HOME},
    {"TV", VANILLA_BTN_TV}, {"L3", VANILLA_BTN_L3}, {"R3", VANILLA_BTN_R3},
    {"LEFT", VANILLA_BTN_LEFT}, {"RIGHT", VANILLA_BTN_RIGHT},
    {"DOWN", VANILLA_BTN_DOWN}, {"UP", VANILLA_BTN_UP},
    {0, 0}
};

// Same convention as SDL: -32768..32767, negative Y = up.
static const name_map_t AXES[] = {
    {"LX", VANILLA_AXIS_L_X}, {"LY", VANILLA_AXIS_L_Y},
    {"RX", VANILLA_AXIS_R_X}, {"RY", VANILLA_AXIS_R_Y},
    {0, 0}
};

static const name_map_t REGIONS[] = {
    {"JPN", VANILLA_REGION_JAPAN}, {"USA", VANILLA_REGION_AMERICA},
    {"EUR", VANILLA_REGION_EUROPE}, {"CHN", VANILLA_REGION_CHINA},
    {"KOR", VANILLA_REGION_SOUTH_KOREA}, {"TWN", VANILLA_REGION_TAIWAN},
    {"AUS", VANILLA_REGION_AUSTRALIA},
    {0, 0}
};

static int lookup(const name_map_t *map, const char *name)
{
    for (int i = 0; map[i].name; i++) {
        if (!strcasecmp(map[i].name, name)) return map[i].id;
    }
    return -1;
}

static const char *name_of(const name_map_t *map, int id)
{
    for (int i = 0; map[i].name; i++) {
        if (map[i].id == id) return map[i].name;
    }
    return "?";
}

static double now_seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

// One line of the bridge's own log (stderr), with the time of day in front,
// so that it can be laid next to AIPlaysAll's log.
static void log_line(const char *fmt, ...)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm tm;
    localtime_r(&tv.tv_sec, &tm);
    fprintf(stderr, "%02d:%02d:%02d.%03d ", tm.tm_hour, tm.tm_min, tm.tm_sec, (int) (tv.tv_usec / 1000));
    va_list va;
    va_start(va, fmt);
    vfprintf(stderr, fmt, va);
    va_end(va);
    fputc('\n', stderr);
}

// ---------------------------------------------------------------------------
// Output to command clients

static void send_line(int fd, const char *fmt, ...)
{
    char line[LINE_MAX_LEN];
    va_list va;
    va_start(va, fmt);
    int n = vsnprintf(line, sizeof(line) - 1, fmt, va);
    va_end(va);
    if (n < 0) return;
    if (n > (int) sizeof(line) - 2) n = sizeof(line) - 2;
    line[n++] = '\n';
    // Command clients are blocking sockets; lines are tiny.
    if (send(fd, line, n, MSG_NOSIGNAL) < 0 && verbose) {
        fprintf(stderr, "send to command client failed: %s\n", strerror(errno));
    }
}

static void broadcast(const char *fmt, ...)
{
    char line[LINE_MAX_LEN];
    va_list va;
    va_start(va, fmt);
    vsnprintf(line, sizeof(line), fmt, va);
    va_end(va);
    log_line("%s", line);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (cmd_clients[i].fd >= 0) send_line(cmd_clients[i].fd, "%s", line);
    }
}

static void vanilla_logger(const char *fmt, va_list args)
{
    if (verbose) vfprintf(stderr, fmt, args);
}

// ---------------------------------------------------------------------------
// Saved console (BSSID + PSK, written after a successful SYNC)

static int load_console(vanilla_connection_t *out)
{
    FILE *f = fopen(console_path, "rb");
    if (!f) return 0;
    size_t n = fread(out, 1, sizeof(*out), f);
    fclose(f);
    // A file from before 28 December 2026 has no region at its end: Vanilla's
    // struct got it later. The console is still the same one.
    if (n == sizeof(out->bssid) + sizeof(out->psk)) {
        out->region = (uint8_t) region_id;
        return 1;
    }
    return n == sizeof(*out);
}

static int save_console(const vanilla_connection_t *c)
{
    char dir[512];
    snprintf(dir, sizeof(dir), "%s", console_path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = 0;
        mkdir(dir, 0700);
    }
    FILE *f = fopen(console_path, "wb");
    if (!f) return 0;
    size_t n = fwrite(c, 1, sizeof(*c), f);
    fclose(f);
    chmod(console_path, 0600);
    return n == sizeof(*c);
}

static int has_console(void)
{
    vanilla_connection_t c;
    return load_console(&c);
}

// ---------------------------------------------------------------------------
// Input

static void release_all(void)
{
    for (int i = 0; BUTTONS[i].name; i++) vanilla_set_button(BUTTONS[i].id, 0);
    for (int i = 0; AXES[i].name; i++) vanilla_set_button(AXES[i].id, 0);
    vanilla_set_touch(-1, -1);
}

// Sync code: the 4 symbols the Wii U shows, as letters
// S(pade) H(eart) D(iamond) C(lub), or as digits 0-3 in that order.
static int parse_sync_code(const char *s, uint16_t *code)
{
    if (strlen(s) != 4) return 0;
    uint16_t v = 0;
    for (int i = 0; i < 4; i++) {
        int d;
        switch (s[i]) {
        case 'S': case 's': case '0': d = 0; break;
        case 'H': case 'h': case '1': d = 1; break;
        case 'D': case 'd': case '2': d = 2; break;
        case 'C': case 'c': case '3': d = 3; break;
        default: return 0;
        }
        v = v * 10 + d;
    }
    *code = v;
    return 1;
}

static void close_all_http_clients(void);

static void stop_vanilla(void)
{
    if (state != STATE_IDLE) {
        close_all_http_clients();
        release_all();
        vanilla_stop();
        state = STATE_IDLE;
        got_first_frame = 0;
    }
}

// ---------------------------------------------------------------------------
// Commands

// "connecting": CONNECT was sent, but no picture came from the Wii U yet.
static const char *state_name(void)
{
    switch (state) {
    case STATE_SYNCING: return "syncing";
    case STATE_CONNECTED: return got_first_frame ? "connected" : "connecting";
    default: return "idle";
    }
}

// The same answer for a wrong token whatever its length or its first
// difference (no hint through the time it takes).
static int token_ok(const char *given);

// ---------------------------------------------------------------------------
// TLS

static SSL_CTX *tls_ctx = NULL;
static char tls_fingerprint[65] = "";   // SHA-256 of the certificate (DER), hex; empty: no TLS
static int tls_offset = 10;             // a TLS port is its plain port + this (0: no TLS)
static char relay_host[INET_ADDRSTRLEN] = "127.0.0.1";
static int plain_cmd_port = 51200, plain_video_port = 51201, plain_http_port = 51202;

// Makes the key and the certificate with openssl when they are not there.
static int make_certificate(const char *cert, const char *key)
{
    if (access(cert, R_OK) == 0 && access(key, R_OK) == 0) return 1;
    char cert_new[600], key_new[600];
    snprintf(cert_new, sizeof(cert_new), "%s.new", cert);
    snprintf(key_new, sizeof(key_new), "%s.new", key);
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        umask(077);
        int null = open("/dev/null", O_WRONLY);
        if (null >= 0) { dup2(null, 1); close(null); }
        execlp("openssl", "openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-nodes", "-days", "3650", "-subj", "/CN=aiplaysall-wiiu-bridge", "-keyout", key_new, "-out", cert_new,
            (char *) NULL);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "aiplaysall-wiiu-bridge: openssl could not make a certificate: no TLS\n");
        unlink(cert_new);
        unlink(key_new);
        return 0;
    }
    chmod(key_new, 0600);
    // The key first: the agent looks for both, so it never finds a certificate without its key.
    if (rename(key_new, key) != 0 || rename(cert_new, cert) != 0) return 0;
    return 1;
}

static int tls_setup(const char *folder)
{
    char cert[540], key[540];
    snprintf(cert, sizeof(cert), "%s/tls-cert.pem", folder);
    snprintf(key, sizeof(key), "%s/tls-key.pem", folder);
    mkdir(folder, 0700);
    if (!make_certificate(cert, key)) return 0;
    tls_ctx = SSL_CTX_new(TLS_server_method());
    if (!tls_ctx) return 0;
    SSL_CTX_set_min_proto_version(tls_ctx, TLS1_2_VERSION);
    if (SSL_CTX_use_certificate_file(tls_ctx, cert, SSL_FILETYPE_PEM) != 1 ||
        SSL_CTX_use_PrivateKey_file(tls_ctx, key, SSL_FILETYPE_PEM) != 1 ||
        SSL_CTX_check_private_key(tls_ctx) != 1) {
        fprintf(stderr, "aiplaysall-wiiu-bridge: %s or %s cannot be used: no TLS\n", cert, key);
        SSL_CTX_free(tls_ctx);
        tls_ctx = NULL;
        return 0;
    }
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    X509 *x509 = SSL_CTX_get0_certificate(tls_ctx);
    if (!x509 || X509_digest(x509, EVP_sha256(), digest, &length) != 1 || length != 32) {
        SSL_CTX_free(tls_ctx);
        tls_ctx = NULL;
        return 0;
    }
    for (unsigned int i = 0; i < length; i++) sprintf(tls_fingerprint + 2 * i, "%02x", digest[i]);
    return 1;
}

// HMAC-SHA256(token, "aiplaysall-pin:" + nonce + ":" + fingerprint), hex.
static void pin_proof(const char *nonce, char out[65])
{
    char message[300];
    int n = snprintf(message, sizeof(message), "aiplaysall-pin:%s:%s", nonce, tls_fingerprint);
    unsigned char mac[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    HMAC(EVP_sha256(), token, (int) strlen(token), (const unsigned char *) message, (size_t) n, mac, &length);
    for (unsigned int i = 0; i < length && i < 32; i++) sprintf(out + 2 * i, "%02x", mac[i]);
    out[64] = 0;
}

// A first line "GET /v1/pin?nonce=<hex> ..." on a plain port: answered (HTTP) and 1, the caller closes.
// 0: not such a line.
static int answer_pin(int fd, const char *line, int plain_port)
{
    if (strncmp(line, "GET /v1/pin", 11) || (line[11] != '?' && line[11] != ' ')) return 0;
    char body[400];
    const char *status = "200 OK";
    const char *n = strstr(line, "nonce=");
    char nonce[129] = "";
    size_t len = 0;
    if (n) {
        n += 6;
        while (len < 128 && ((n[len] >= '0' && n[len] <= '9') || (n[len] >= 'a' && n[len] <= 'f'))) { nonce[len] = n[len]; len++; }
        nonce[len] = 0;
    }
    if (!tls_ctx || !token[0]) {
        status = "404 Not Found";
        snprintf(body, sizeof(body), "{\"error\": \"this bridge has no TLS port\"}");
    } else if (len < 32 || (n[len] && n[len] != ' ' && n[len] != '&' && n[len] != '\r' && n[len] != '\n')) {
        status = "400 Bad Request";
        snprintf(body, sizeof(body), "{\"error\": \"nonce: 32 to 128 hex digits\"}");
    } else {
        char proof[65];
        pin_proof(nonce, proof);
        snprintf(body, sizeof(body), "{\"ok\": true, \"port\": %d, \"fingerprint\": \"%s\", \"proof\": \"%s\"}",
            plain_port + tls_offset, tls_fingerprint, proof);
    }
    char reply[600];
    int m = snprintf(reply, sizeof(reply),
        "HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
        status, strlen(body), body);
    if (m > 0) send(fd, reply, (size_t) m, MSG_NOSIGNAL | MSG_DONTWAIT);
    return 1;
}

typedef struct {
    int fd;             // the client, still to be decrypted
    int target;         // the plain port it is passed on to
} relay_t;

static int write_all(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t n = send(fd, data, length, MSG_NOSIGNAL);
        if (n <= 0) return 0;
        data += n;
        length -= (size_t) n;
    }
    return 1;
}

// One TLS client: the handshake, then everything both ways between it and the plain port.
static void *tls_relay(void *arg)
{
    relay_t r = *(relay_t *) arg;
    free(arg);
    SSL *ssl = SSL_new(tls_ctx);
    int up = -1;
    struct timeval handshake = {10, 0}, none = {0, 0};
    setsockopt(r.fd, SOL_SOCKET, SO_RCVTIMEO, &handshake, sizeof(handshake));
    if (!ssl || SSL_set_fd(ssl, r.fd) != 1 || SSL_accept(ssl) != 1) goto done;
    setsockopt(r.fd, SOL_SOCKET, SO_RCVTIMEO, &none, sizeof(none));
    up = socket(AF_INET, SOCK_STREAM, 0);
    if (up < 0) goto done;
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(r.target);
    inet_pton(AF_INET, relay_host, &a.sin_addr);
    if (connect(up, (struct sockaddr *) &a, sizeof(a)) != 0) goto done;
    int one = 1;
    setsockopt(up, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    char buf[16384];
    for (;;) {
        struct pollfd p[2] = {{r.fd, POLLIN, 0}, {up, POLLIN, 0}};
        if (SSL_pending(ssl) == 0 && poll(p, 2, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (SSL_pending(ssl) > 0 || (p[0].revents & (POLLIN | POLLHUP | POLLERR))) {
            int n = SSL_read(ssl, buf, sizeof(buf));
            if (n <= 0) {
                int e = SSL_get_error(ssl, n);
                if (e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE) continue;
                break;
            }
            if (!write_all(up, buf, (size_t) n)) break;
        }
        if (p[1].revents & (POLLIN | POLLHUP | POLLERR)) {
            ssize_t n = recv(up, buf, sizeof(buf), 0);
            if (n <= 0) break;
            if (SSL_write(ssl, buf, (int) n) <= 0) break;
        }
    }
done:
    if (ssl) {
        SSL_shutdown(ssl);
        SSL_free(ssl);
    }
    ERR_clear_error();
    if (up >= 0) close(up);
    close(r.fd);
    return NULL;
}

typedef struct {
    int lfd;
    int target;
} tls_port_t;

static void *tls_accept_loop(void *arg)
{
    tls_port_t port = *(tls_port_t *) arg;
    free(arg);
    while (!quit_requested) {
        int fd = accept(port.lfd, NULL, NULL);
        if (fd < 0) {
            if (errno == EINTR) continue;
            break;
        }
        int one = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        relay_t *r = malloc(sizeof(relay_t));
        pthread_t thread;
        if (!r) { close(fd); continue; }
        r->fd = fd;
        r->target = port.target;
        if (pthread_create(&thread, NULL, tls_relay, r) != 0) { free(r); close(fd); continue; }
        pthread_detach(thread);
    }
    return NULL;
}

static int start_tls_port(const char *bind_addr, int plain_port);

// ---------------------------------------------------------------------------

static int token_ok(const char *given)
{
    size_t want = strlen(token), have = strlen(given);
    unsigned char diff = (unsigned char) (want != have);
    for (size_t i = 0; i < want; i++) {
        diff |= (unsigned char) (token[i] ^ (i < have ? given[i] : 0));
    }
    return diff == 0;
}

// The first line of a client on the command or the H.264 port: "AUTH <token>".
static int auth_line_ok(const char *line)
{
    if (strncasecmp(line, "AUTH ", 5)) return 0;
    const char *t = line + 5;
    while (*t == ' ') t++;
    char given[sizeof(token)];
    size_t n = 0;
    while (t[n] && t[n] != '\r' && t[n] != ' ' && n < sizeof(given) - 1) { given[n] = t[n]; n++; }
    given[n] = 0;
    return token_ok(given);
}

// Reads the token: one line, letters and digits, 16 to 128 of them. 1: read,
// 0: no such file, -1: a file that is not a token.
static int load_token(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256] = "";
    if (!fgets(line, sizeof(line), f)) line[0] = 0;
    fclose(f);
    size_t n = strcspn(line, "\r\n");
    line[n] = 0;
    if (n < 16 || n > 128) return -1;
    for (size_t i = 0; i < n; i++) {
        char c = line[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return -1;
    }
    memcpy(token, line, n + 1);
    return 1;
}

static void handle_command(int fd, char *line)
{
    char *argv[4] = {0};
    int argc = 0;
    for (char *tok = strtok(line, " \t\r"); tok && argc < 4; tok = strtok(NULL, " \t\r")) {
        argv[argc++] = tok;
    }
    if (argc == 0) return;
    const char *cmd = argv[0];

    if (!strcasecmp(cmd, "PING")) {
        send_line(fd, "OK PONG");
    } else if (!strcasecmp(cmd, "STATUS")) {
        // STATE and CONSOLE first (older AIPlaysAll reads only those); the
        // rest is for the log.
        send_line(fd, "OK STATE %s CONSOLE %s REGION %s FRAMES %lu LAST_ERROR %d",
            state_name(), has_console() ? "yes" : "no", name_of(REGIONS, region_id), frames_since_connect, last_error);
    } else if (!strcasecmp(cmd, "BTN") && argc == 3) {
        int id = lookup(BUTTONS, argv[1]);
        if (id < 0) { send_line(fd, "ERR unknown button %s", argv[1]); return; }
        vanilla_set_button(id, atoi(argv[2]) ? INT16_MAX : 0);
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "AXIS") && argc == 3) {
        int id = lookup(AXES, argv[1]);
        if (id < 0) { send_line(fd, "ERR unknown axis %s", argv[1]); return; }
        long v = strtol(argv[2], NULL, 10);
        if (v < -32768) v = -32768;
        if (v > 32767) v = 32767;
        vanilla_set_button(id, (int32_t) v);
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "TOUCH") && argc == 2 && !strcasecmp(argv[1], "OFF")) {
        vanilla_set_touch(-1, -1);
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "TOUCH") && argc == 3) {
        int x = atoi(argv[1]), y = atoi(argv[2]);
        if (x < 0 || x > 853 || y < 0 || y > 479) { send_line(fd, "ERR touch must be 0..853 0..479"); return; }
        vanilla_set_touch(x, y);
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "RELEASE")) {
        release_all();
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "IDR")) {
        vanilla_request_idr();
        send_line(fd, "OK");
    } else if (!strcasecmp(cmd, "SYNC") && argc == 2) {
        uint16_t code;
        if (!parse_sync_code(argv[1], &code)) { send_line(fd, "ERR sync code is 4 of S,H,D,C (spade, heart, diamond, club)"); return; }
        stop_vanilla();
        log_line("SYNC %s (code %u, region %s)", argv[1], (unsigned) code, name_of(REGIONS, region_id));
        int r = vanilla_sync(code, VANILLA_ADDRESS_LOCAL);
        if (r != VANILLA_SUCCESS) { log_line("sync failed to start (%d)", r); send_line(fd, "ERR sync failed to start (%d)", r); return; }
        state = STATE_SYNCING;
        send_line(fd, "OK SYNCING");
    } else if (!strcasecmp(cmd, "CONNECT")) {
        vanilla_connection_t c;
        if (!load_console(&c)) { send_line(fd, "ERR no console saved, SYNC first"); return; }
        stop_vanilla();
        log_line("CONNECT to the saved console %02x:%02x:%02x:%02x:%02x:%02x (region %s)",
            c.bssid.bssid[0], c.bssid.bssid[1], c.bssid.bssid[2], c.bssid.bssid[3], c.bssid.bssid[4], c.bssid.bssid[5],
            name_of(REGIONS, region_id));
        int r = vanilla_start(VANILLA_ADDRESS_LOCAL, c.bssid, c.psk);
        if (r != VANILLA_SUCCESS) { log_line("connect failed to start (%d)", r); send_line(fd, "ERR connect failed to start (%d)", r); return; }
        state = STATE_CONNECTED;
        got_first_frame = 0;
        frames_since_connect = 0;
        connect_started = now_seconds();
        stats_since = connect_started;
        stats_frames = stats_jpegs = 0;
        send_line(fd, "OK CONNECTING");
    } else if (!strcasecmp(cmd, "DISCONNECT")) {
        log_line("DISCONNECT");
        stop_vanilla();
        send_line(fd, "OK");
    } else {
        send_line(fd, "ERR unknown command");
    }
}

// ---------------------------------------------------------------------------
// Video

static int is_keyframe(const uint8_t *data, size_t size)
{
    // Vanilla puts SPS (NAL type 7) first on every IDR frame.
    return size > 4 && memcmp(data, "\x00\x00\x00\x01", 4) == 0 && (data[4] & 0x1F) == 7;
}

static void close_video_client(int i)
{
    close(video_clients[i].fd);
    video_clients[i].fd = -1;
}

static void send_video(const uint8_t *data, size_t size)
{
    int key = is_keyframe(data, size);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        video_client_t *vc = &video_clients[i];
        if (vc->fd < 0 || !vc->authed) continue;
        if (vc->waiting_for_idr) {
            if (!key) continue;
            vc->waiting_for_idr = 0;
        }
        size_t off = 0;
        while (off < size) {
            ssize_t n = send(vc->fd, data + off, size - off, MSG_NOSIGNAL | MSG_DONTWAIT);
            if (n > 0) { off += n; continue; }
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        if (off < size) {
            // Too slow (or gone). A half-sent frame breaks the stream, so drop it.
            log_line("video client too slow or closed, dropping it");
            close_video_client(i);
        }
    }
}

// ---------------------------------------------------------------------------
// JPEG pictures for HTTP clients: H.264 in, through ffmpeg, JPEG out.

static pid_t decoder_pid = -1;
static int decoder_in = -1;          // H.264 to ffmpeg
static int decoder_out = -1;         // MJPEG from ffmpeg
static int decoder_need_key = 1;     // feed only from a keyframe on
static uint8_t *jpeg_buf = NULL;
static size_t jpeg_len = 0, jpeg_cap = 0;

static int streaming_http_clients(void)
{
    int n = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (http_clients[i].fd >= 0 && http_clients[i].streaming) n++;
    }
    return n;
}

static void stop_decoder(void)
{
    if (decoder_pid < 0) return;
    if (decoder_in >= 0) close(decoder_in);
    if (decoder_out >= 0) close(decoder_out);
    decoder_in = decoder_out = -1;
    kill(decoder_pid, SIGTERM);
    waitpid(decoder_pid, NULL, 0);
    decoder_pid = -1;
    jpeg_len = 0;
}

static int start_decoder(void)
{
    int in_pipe[2], out_pipe[2];
    if (pipe(in_pipe) < 0) return 0;
    if (pipe(out_pipe) < 0) {
        close(in_pipe[0]);
        close(in_pipe[1]);
        return 0;
    }
    char fps[16], quality[16];
    snprintf(fps, sizeof(fps), "fps=%d", jpeg_fps);
    snprintf(quality, sizeof(quality), "%d", jpeg_quality);

    pid_t pid = fork();
    if (pid < 0) {
        close(in_pipe[0]); close(in_pipe[1]); close(out_pipe[0]); close(out_pipe[1]);
        return 0;
    }
    if (pid == 0) {
        dup2(in_pipe[0], 0);
        dup2(out_pipe[1], 1);
        for (int fd = 3; fd < 1024; fd++) close(fd);
        // The GamePad stream runs at about 60 frames a second; raw H.264 has
        // no timestamps, so say so, or the fps filter counts wrong.
        execlp("ffmpeg", "ffmpeg", "-hide_banner", "-loglevel", "error",
            "-fflags", "nobuffer", "-flags", "low_delay",
            "-framerate", "60", "-f", "h264", "-i", "pipe:0",
            "-vf", fps, "-q:v", quality, "-f", "image2pipe", "-c:v", "mjpeg", "pipe:1",
            (char *) NULL);
        _exit(127);
    }
    close(in_pipe[0]);
    close(out_pipe[1]);
    decoder_in = in_pipe[1];
    decoder_out = out_pipe[0];
    fcntl(decoder_in, F_SETFL, fcntl(decoder_in, F_GETFL) | O_NONBLOCK);
    fcntl(decoder_out, F_SETFL, fcntl(decoder_out, F_GETFL) | O_NONBLOCK);
    decoder_pid = pid;
    decoder_need_key = 1;
    jpeg_len = 0;
    vanilla_request_idr();
    log_line("started ffmpeg for the JPEG pictures");
    return 1;
}

static void close_http_client(int i)
{
    close(http_clients[i].fd);
    http_clients[i].fd = -1;
    http_clients[i].streaming = 0;
    http_clients[i].len = 0;
    if (streaming_http_clients() == 0) stop_decoder();
}

static void feed_decoder(const uint8_t *data, size_t size, int key)
{
    if (decoder_pid < 0) return;
    if (decoder_need_key) {
        if (!key) return;
        decoder_need_key = 0;
    }
    size_t off = 0;
    while (off < size) {
        ssize_t n = write(decoder_in, data + off, size - off);
        if (n > 0) { off += n; continue; }
        if (n < 0 && errno == EINTR) continue;
        break;
    }
    if (off < size) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // ffmpeg is behind. What was cut off breaks the frames that follow,
            // so wait for the next keyframe (and ask for one).
            decoder_need_key = 1;
            vanilla_request_idr();
        } else {
            log_line("ffmpeg stopped taking the video (is ffmpeg installed?)");
            stop_decoder();
        }
    }
}

static void send_jpeg(const uint8_t *data, size_t size)
{
    char head[128];
    int head_len = snprintf(head, sizeof(head),
        "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %zu\r\n\r\n", size);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        http_client_t *hc = &http_clients[i];
        if (hc->fd < 0 || !hc->streaming) continue;
        struct iovec parts[3] = {
            {head, (size_t) head_len},
            {(void *) data, size},
            {"\r\n", 2},
        };
        size_t total = head_len + size + 2;
        struct msghdr msg = {0};
        msg.msg_iov = parts;
        msg.msg_iovlen = 3;
        ssize_t n = sendmsg(hc->fd, &msg, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (n == (ssize_t) total) jpegs_sent++;
        if (n != (ssize_t) total) {
            // A picture cut in two breaks the stream: let the client connect again.
            log_line("picture client too slow or closed, dropping it");
            close_http_client(i);
        }
    }
}

// What ffmpeg wrote: JPEG pictures one after the other, each from FF D8 to
// FF D9 (FF D9 does not occur inside a picture: an FF there is followed by 00).
static void read_decoder(void)
{
    if (decoder_out < 0) return;
    for (;;) {
        if (jpeg_cap - jpeg_len < 65536) {
            size_t cap = jpeg_cap ? jpeg_cap * 2 : 262144;
            if (cap > (16u << 20)) {
                jpeg_len = 0;
                cap = jpeg_cap;
            } else {
                uint8_t *b = realloc(jpeg_buf, cap);
                if (!b) { jpeg_len = 0; return; }
                jpeg_buf = b;
                jpeg_cap = cap;
            }
        }
        ssize_t n = read(decoder_out, jpeg_buf + jpeg_len, jpeg_cap - jpeg_len);
        if (n == 0) {
            log_line("ffmpeg ended");
            stop_decoder();
            return;
        }
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno != EAGAIN && errno != EWOULDBLOCK) stop_decoder();
            return;
        }
        size_t scan_from = jpeg_len > 0 ? jpeg_len - 1 : 0;
        jpeg_len += n;
        size_t start = 0;
        for (size_t k = scan_from; k + 1 < jpeg_len; k++) {
            if (jpeg_buf[k] == 0xFF && jpeg_buf[k + 1] == 0xD9 && k + 2 - start > 4) {
                if (jpeg_buf[start] == 0xFF && jpeg_buf[start + 1] == 0xD8) {
                    send_jpeg(jpeg_buf + start, k + 2 - start);
                    if (decoder_pid < 0) return;
                }
                start = k + 2;
                k++;
            }
        }
        if (start > 0) {
            memmove(jpeg_buf, jpeg_buf + start, jpeg_len - start);
            jpeg_len -= start;
        }
    }
}

static void http_reply(int fd, const char *status, const char *json)
{
    char buf[512];
    int n = snprintf(buf, sizeof(buf),
        "HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
        status, strlen(json), json);
    if (n > 0) send(fd, buf, n, MSG_NOSIGNAL | MSG_DONTWAIT);
}

static void handle_http_request(int i)
{
    http_client_t *hc = &http_clients[i];
    if (answer_pin(hc->fd, hc->buf, plain_http_port)) {
        close_http_client(i);
    } else if (!strncmp(hc->buf, "GET /v1/ping", 12)) {
        http_reply(hc->fd, "200 OK", "{\"ok\": true}");
        close_http_client(i);
    } else if (!strncmp(hc->buf, "GET /v1/video", 13)) {
        if (token[0]) {
            // "Authorization: Bearer <token>", the header's name in any case.
            int ok = 0;
            for (char *h = strchr(hc->buf, '\n'); h && !ok; h = strchr(h, '\n')) {
                h++;
                if (!strncasecmp(h, "Authorization:", 14)) {
                    char *v = h + 14;
                    while (*v == ' ') v++;
                    if (!strncasecmp(v, "Bearer ", 7)) {
                        char given[sizeof(token)];
                        size_t n = 0;
                        v += 7;
                        while (*v == ' ') v++;
                        while (v[n] && v[n] != '\r' && v[n] != '\n' && v[n] != ' ' && n < sizeof(given) - 1) {
                            given[n] = v[n]; n++;
                        }
                        given[n] = 0;
                        ok = token_ok(given);
                    }
                }
            }
            if (!ok) {
                log_line("a picture client sent no or a wrong token");
                http_reply(hc->fd, "401 Unauthorized", "{\"error\": \"the token is missing or wrong\"}");
                close_http_client(i);
                return;
            }
        }
        if (state != STATE_CONNECTED) {
            log_line("a picture client asked for pictures, but the Wii U is not connected (503)");
            http_reply(hc->fd, "503 Service Unavailable",
                "{\"error\": \"the Wii U is not connected to the bridge (run Connect the GamePad first)\"}");
            close_http_client(i);
            return;
        }
        static const char head[] =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: close\r\n\r\n";
        int sndbuf = 1 << 20;
        setsockopt(hc->fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
        if (send(hc->fd, head, sizeof(head) - 1, MSG_NOSIGNAL) != (ssize_t) sizeof(head) - 1) {
            close_http_client(i);
            return;
        }
        hc->streaming = 1;
        log_line("a picture client gets pictures (%d fps)", jpeg_fps);
        if (decoder_pid < 0 && !start_decoder()) {
            log_line("could not start ffmpeg");
            close_http_client(i);
        }
    } else {
        http_reply(hc->fd, "404 Not Found", "{\"error\": \"not here: try /v1/video\"}");
        close_http_client(i);
    }
}

static void accept_http_client(int lfd)
{
    int fd = accept(lfd, NULL, NULL);
    if (fd < 0) return;
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (http_clients[i].fd < 0) {
            http_clients[i].fd = fd;
            http_clients[i].len = 0;
            http_clients[i].streaming = 0;
            return;
        }
    }
    http_reply(fd, "503 Service Unavailable", "{\"error\": \"too many viewers\"}");
    close(fd);
}

static void read_http_client(int i)
{
    http_client_t *hc = &http_clients[i];
    char tmp[1024];
    ssize_t n = recv(hc->fd, tmp, sizeof(tmp), 0);
    if (n <= 0) {
        close_http_client(i);
        return;
    }
    if (hc->streaming) return;  // nothing more is expected; ignore it
    size_t room = sizeof(hc->buf) - 1 - hc->len;
    if ((size_t) n > room) n = room;
    memcpy(hc->buf + hc->len, tmp, n);
    hc->len += n;
    hc->buf[hc->len] = 0;
    if (strstr(hc->buf, "\r\n\r\n") || strstr(hc->buf, "\n\n")) {
        handle_http_request(i);
    } else if (hc->len >= sizeof(hc->buf) - 1) {
        http_reply(hc->fd, "413 Payload Too Large", "{\"error\": \"request too long\"}");
        close_http_client(i);
    }
}

static void close_all_http_clients(void)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (http_clients[i].fd >= 0) close_http_client(i);
    }
    stop_decoder();
}

static void play_test_h264(void)
{
    // About 1.5 MB/s, more than the GamePad sends; ffmpeg keeps up or skips.
    static uint8_t chunk[4096];
    state = STATE_CONNECTED;
    got_first_frame = 1;
    size_t n = fread(chunk, 1, sizeof(chunk), test_h264);
    if (n == 0) {
        rewind(test_h264);
        decoder_need_key = 1;
        return;
    }
    send_video(chunk, n);
    feed_decoder(chunk, n, is_keyframe(chunk, n));
}

static void handle_vanilla_events(void)
{
    if (state == STATE_IDLE) return;

    vanilla_event_t ev;
    while (state != STATE_IDLE && vanilla_poll_event(&ev)) {
        switch (ev.type) {
        case VANILLA_EVENT_VIDEO:
            frames_since_connect++;
            if (!got_first_frame) {
                got_first_frame = 1;
                log_line("first picture from the Wii U, %.1f s after CONNECT", now_seconds() - connect_started);
                broadcast("EVENT CONNECTED");
            }
            send_video(ev.data, ev.size);
            feed_decoder(ev.data, ev.size, is_keyframe(ev.data, ev.size));
            break;
        case VANILLA_EVENT_SYNC: {
            vanilla_sync_event_t *s = (vanilla_sync_event_t *) ev.data;
            int ok = save_console(&s->data);
            vanilla_free_event(&ev);
            stop_vanilla();
            if (ok) broadcast("EVENT SYNCED");
            else broadcast("EVENT ERROR could not save console to %s", console_path);
            continue;
        }
        case VANILLA_EVENT_ERROR: {
            int err = ev.data ? *(int *) ev.data : 0;
            if (err == VANILLA_ERR_REG_DOMAIN) {
                // Only a warning: Vanilla goes on with the pairing or the link.
                log_line("the Wi-Fi country of the Pi is not US, and the region is USA: the Wii U may use a channel that the adapter does not see");
                broadcast("EVENT WARNING %d", err);
                break;
            }
            int was = state;
            unsigned long frames = frames_since_connect;
            vanilla_free_event(&ev);
            stop_vanilla();
            last_error = err;
            if (was == STATE_CONNECTED) {
                log_line("the link to the Wii U ended after %lu frames (%.1f s after CONNECT)", frames, now_seconds() - connect_started);
            }
            broadcast("EVENT ERROR %d", err);
            continue;
        }
        default:
            // Audio, vibration, mic and brightness are not used by AIPlaysAll yet.
            break;
        }
        vanilla_free_event(&ev);
    }
}

// ---------------------------------------------------------------------------
// Sockets

static int listen_on(const char *bind_addr, int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    if (inet_pton(AF_INET, bind_addr, &a.sin_addr) != 1) {
        fprintf(stderr, "bad bind address %s\n", bind_addr);
        close(fd);
        return -1;
    }
    if (bind(fd, (struct sockaddr *) &a, sizeof(a)) < 0 || listen(fd, 4) < 0) {
        fprintf(stderr, "cannot listen on %s:%d: %s\n", bind_addr, port, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

static int start_tls_port(const char *bind_addr, int plain_port)
{
    int lfd = listen_on(bind_addr, plain_port + tls_offset);
    if (lfd < 0) return 0;
    tls_port_t *port = malloc(sizeof(tls_port_t));
    pthread_t thread;
    if (!port) { close(lfd); return 0; }
    port->lfd = lfd;
    port->target = plain_port;
    if (pthread_create(&thread, NULL, tls_accept_loop, port) != 0) { free(port); close(lfd); return 0; }
    pthread_detach(thread);
    return 1;
}

static void accept_cmd_client(int lfd)
{
    struct sockaddr_in from = {0};
    socklen_t from_len = sizeof(from);
    int fd = accept(lfd, (struct sockaddr *) &from, &from_len);
    if (fd < 0) return;
    char from_ip[INET_ADDRSTRLEN] = "?";
    inet_ntop(AF_INET, &from.sin_addr, from_ip, sizeof(from_ip));
    log_line("command client from %s (state %s)", from_ip, state_name());
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    // A computer that goes away without closing (power, Wi-Fi, a cable) is
    // noticed in about 11 s: no answer to 3 keepalives 2 s apart after 5 s
    // of silence. recv() then fails and command_client_gone() releases.
    int idle = 5, interval = 2, count = 3;
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (cmd_clients[i].fd < 0) {
            cmd_clients[i].fd = fd;
            cmd_clients[i].len = 0;
            cmd_clients[i].authed = !token[0];
            // "auth": send "AUTH <token>" first.
            if (token[0]) send_line(fd, "HELLO aiplaysall-wiiu-bridge %d auth", BRIDGE_VERSION);
            else send_line(fd, "HELLO aiplaysall-wiiu-bridge %d", BRIDGE_VERSION);
            return;
        }
    }
    send_line(fd, "ERR too many clients");
    close(fd);
}

static void accept_video_client(int lfd)
{
    int fd = accept(lfd, NULL, NULL);
    if (fd < 0) return;
    int one = 1, sndbuf = 1 << 20;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (video_clients[i].fd < 0) {
            video_clients[i].fd = fd;
            video_clients[i].waiting_for_idr = 1;
            video_clients[i].authed = !token[0];
            video_clients[i].len = 0;
            if (state == STATE_CONNECTED && video_clients[i].authed) vanilla_request_idr();
            return;
        }
    }
    close(fd);
}

// A client of the H.264 port that has not sent its token yet: its first line.
static void read_video_client(int i)
{
    video_client_t *vc = &video_clients[i];
    char tmp[LINE_MAX_LEN];
    ssize_t n = recv(vc->fd, tmp, sizeof(tmp), 0);
    if (n <= 0) {
        close_video_client(i);
        return;
    }
    if (vc->authed) return;     // nothing more is expected; ignore it
    for (ssize_t k = 0; k < n; k++) {
        if (tmp[k] == '\n') {
            vc->buf[vc->len] = 0;
            if (answer_pin(vc->fd, vc->buf, plain_video_port) || !auth_line_ok(vc->buf)) {
                close_video_client(i);
                return;
            }
            vc->authed = 1;
            if (state == STATE_CONNECTED) vanilla_request_idr();
            return;
        }
        if (vc->len < sizeof(vc->buf) - 1) vc->buf[vc->len++] = tmp[k];
        else { close_video_client(i); return; }
    }
}

// A command client that sent the token is gone (closed, or its computer or
// network went away and the keepalive gave up). When no other such client is
// left, nobody can release what it held: the bridge lets go of every button,
// stick and the touch screen itself, so that the GamePad does not keep a
// button pressed on the Wii U. A client that never sent the token held nothing.
static void command_client_gone(int was_authed)
{
    if (!was_authed || state == STATE_IDLE) return;
    for (int k = 0; k < MAX_CLIENTS; k++) {
        if (cmd_clients[k].fd >= 0 && cmd_clients[k].authed) return;
    }
    release_all();
    log_line("the last command client is gone: released every button, stick and touch");
}

static void read_cmd_client(int i)
{
    cmd_client_t *c = &cmd_clients[i];
    char tmp[LINE_MAX_LEN];
    ssize_t n = recv(c->fd, tmp, sizeof(tmp), 0);
    if (n <= 0) {
        close(c->fd);
        c->fd = -1;
        command_client_gone(c->authed);
        return;
    }
    for (ssize_t k = 0; k < n; k++) {
        char ch = tmp[k];
        if (ch == '\n') {
            c->buf[c->len] = 0;
            c->len = 0;
            if (!c->authed) {
                if (answer_pin(c->fd, c->buf, plain_cmd_port)) {
                    close(c->fd);
                    c->fd = -1;
                    return;
                }
                if (!auth_line_ok(c->buf)) {
                    log_line("a command client sent no or a wrong token: closed");
                    send_line(c->fd, "ERR the token is missing or wrong: send AUTH <token> first");
                    close(c->fd);
                    c->fd = -1;
                    return;
                }
                c->authed = 1;
                send_line(c->fd, "OK AUTH");
                continue;
            }
            handle_command(c->fd, c->buf);
            if (c->fd < 0) return;
        } else if (c->len < sizeof(c->buf) - 1) {
            c->buf[c->len++] = ch;
        }
    }
}

static void on_signal(int sig)
{
    (void) sig;
    quit_requested = 1;
}

static void usage(const char *argv0)
{
    fprintf(stderr,
        "Usage: %s [options]\n"
        "  --bind <ip>         address to listen on (default 0.0.0.0 with a token,\n"
        "                      127.0.0.1 without one)\n"
        "  --token-file <file> the token every client has to send (default\n"
        "                      ~/.aiplaysall-agent/token, the token of AIPlaysAll's agent)\n"
        "  --no-token          ask no token (anyone who reaches the ports can use the GamePad)\n"
        "  --cmd-port <port>   command port (default 51200)\n"
        "  --video-port <port> H.264 video port (default 51201)\n"
        "  --http-port <port>  JPEG pictures over HTTP, for AIPlaysAll (default 51202)\n"
        "  --tls-offset <n>    each port has a TLS twin this much higher (default 10; 0: no TLS)\n"
        "  --fps <n>           JPEG pictures a second, 1 to 30 (default 10)\n"
        "  --quality <q>       JPEG quality as ffmpeg's -q:v, 2 (best) to 31 (default 5)\n"
        "  --region <r>        GamePad region: EUR USA JPN AUS KOR CHN TWN (default EUR)\n"
        "  --console <file>    where the synced console is stored\n"
        "                      (default ~/.config/aiplaysall-wiiu/console.bin)\n"
        "  --verbose           print Vanilla's log\n"
        "  --test-h264 <file>  no Wii U: play this raw H.264 file (in a loop) as the GamePad\n"
        "                      screen, to try the pictures for AIPlaysAll\n"
        "Run 'sudo vanilla-pipe -local <wifi-interface>' first.\n", argv0);
}

int main(int argc, char **argv)
{
    const char *bind_addr = NULL;
    const char *token_file = NULL;
    char token_folder[512] = "";
    int no_token = 0;
    int cmd_port = 51200, video_port = 51201, http_port = 51202;

    const char *home = getenv("HOME");
    snprintf(console_path, sizeof(console_path), "%s/.config/aiplaysall-wiiu/console.bin", home ? home : ".");

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *next = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (!strcmp(a, "--bind") && next) { bind_addr = next; i++; }
        else if (!strcmp(a, "--token-file") && next) { token_file = next; i++; }
        else if (!strcmp(a, "--no-token")) { no_token = 1; }
        else if (!strcmp(a, "--cmd-port") && next) { cmd_port = atoi(next); i++; }
        else if (!strcmp(a, "--video-port") && next) { video_port = atoi(next); i++; }
        else if (!strcmp(a, "--http-port") && next) { http_port = atoi(next); i++; }
        else if (!strcmp(a, "--tls-offset") && next) { tls_offset = atoi(next); i++; }
        else if (!strcmp(a, "--fps") && next) {
            jpeg_fps = atoi(next);
            if (jpeg_fps < 1 || jpeg_fps > 30) { usage(argv[0]); return 1; }
            i++;
        }
        else if (!strcmp(a, "--quality") && next) {
            jpeg_quality = atoi(next);
            if (jpeg_quality < 2 || jpeg_quality > 31) { usage(argv[0]); return 1; }
            i++;
        }
        else if (!strcmp(a, "--region") && next) {
            region_id = lookup(REGIONS, next);
            if (region_id < 0) { usage(argv[0]); return 1; }
            i++;
        }
        else if (!strcmp(a, "--console") && next) { snprintf(console_path, sizeof(console_path), "%s", next); i++; }
        else if (!strcmp(a, "--verbose")) { verbose = 1; }
        else if (!strcmp(a, "--test-h264") && next) {
            test_h264 = fopen(next, "rb");
            if (!test_h264) { perror(next); return 1; }
            i++;
        }
        else { usage(argv[0]); return 1; }
    }

    if (!no_token) {
        char default_file[512];
        snprintf(default_file, sizeof(default_file), "%s/.aiplaysall-agent/token", home ? home : ".");
        const char *path = token_file ? token_file : default_file;
        snprintf(token_folder, sizeof(token_folder), "%s", path);
        char *slash = strrchr(token_folder, '/');
        if (slash) *slash = 0; else snprintf(token_folder, sizeof(token_folder), ".");
        int got = load_token(path);
        if (got < 0 || (got == 0 && token_file)) {
            fprintf(stderr, "%s is not a token (one line of 16 to 128 letters and digits)\n", path);
            return 1;
        }
        if (got > 0) fprintf(stderr, "aiplaysall-wiiu-bridge: clients have to send the token of %s\n", path);
    }
    if (!bind_addr) bind_addr = token[0] ? "0.0.0.0" : "127.0.0.1";
    if (!token[0] && !strcmp(bind_addr, "127.0.0.1")) {
        fprintf(stderr, "aiplaysall-wiiu-bridge: no token, so only programs on this Pi can use the GamePad. For AIPlaysAll on "
            "another computer: --token-file <file> (the token AIPlaysAll has), or --bind 0.0.0.0 --no-token\n");
    } else if (!token[0]) {
        fprintf(stderr, "aiplaysall-wiiu-bridge: WARNING: no token, so anyone who reaches %s can use the GamePad\n", bind_addr);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        cmd_clients[i].fd = -1;
        video_clients[i].fd = -1;
        http_clients[i].fd = -1;
        http_clients[i].streaming = 0;
        http_clients[i].len = 0;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);

    vanilla_install_logger(vanilla_logger);
    vanilla_set_region(region_id);
    vanilla_set_battery_status(VANILLA_BATTERY_STATUS_FULL);

    int cmd_lfd = listen_on(bind_addr, cmd_port);
    int vid_lfd = listen_on(bind_addr, video_port);
    int http_lfd = listen_on(bind_addr, http_port);
    if (cmd_lfd < 0 || vid_lfd < 0 || http_lfd < 0) return 1;
    plain_cmd_port = cmd_port;
    plain_video_port = video_port;
    plain_http_port = http_port;

    // TLS only with a token: the proof of /v1/pin is made with it.
    if (token[0] && tls_offset > 0 && token_folder[0]) {
        if (strcmp(bind_addr, "0.0.0.0") != 0) snprintf(relay_host, sizeof(relay_host), "%s", bind_addr);
        if (tls_setup(token_folder) &&
            start_tls_port(bind_addr, cmd_port) && start_tls_port(bind_addr, video_port) && start_tls_port(bind_addr, http_port)) {
            log_line("TLS on %d, %d and %d, certificate SHA-256 %s", cmd_port + tls_offset, video_port + tls_offset,
                http_port + tls_offset, tls_fingerprint);
        } else {
            tls_fingerprint[0] = 0;
            if (tls_ctx) { SSL_CTX_free(tls_ctx); tls_ctx = NULL; }
            log_line("no TLS: AIPlaysAll reaches this bridge without encryption");
        }
    }

    log_line("aiplaysall-wiiu-bridge %d: commands on %s:%d, H.264 on %d, JPEG over HTTP on %d, region %s, console file %s (%s)",
        BRIDGE_VERSION, bind_addr, cmd_port, video_port, http_port, name_of(REGIONS, region_id), console_path,
        has_console() ? "paired" : "not paired yet");

    while (!quit_requested) {
        // idx: -1 command listener, -2 H.264 listener, -3 HTTP listener,
        // -4 ffmpeg's output, 0.. a command client, 100.. an HTTP client,
        // 200.. an H.264 client (only its token is read).
        struct pollfd pfds[4 + 3 * MAX_CLIENTS];
        int idx[4 + 3 * MAX_CLIENTS];
        int n = 0;
        pfds[n].fd = cmd_lfd; pfds[n].events = POLLIN; idx[n++] = -1;
        pfds[n].fd = vid_lfd; pfds[n].events = POLLIN; idx[n++] = -2;
        pfds[n].fd = http_lfd; pfds[n].events = POLLIN; idx[n++] = -3;
        if (decoder_out >= 0) {
            pfds[n].fd = decoder_out; pfds[n].events = POLLIN; idx[n++] = -4;
        }
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (cmd_clients[i].fd >= 0) {
                pfds[n].fd = cmd_clients[i].fd; pfds[n].events = POLLIN; idx[n++] = i;
            }
            if (http_clients[i].fd >= 0) {
                pfds[n].fd = http_clients[i].fd; pfds[n].events = POLLIN; idx[n++] = 100 + i;
            }
            if (video_clients[i].fd >= 0) {
                pfds[n].fd = video_clients[i].fd; pfds[n].events = POLLIN; idx[n++] = 200 + i;
            }
        }

        // Short timeout so video frames from Vanilla go out quickly.
        int r = poll(pfds, n, state == STATE_IDLE ? 100 : 2);
        if (r < 0 && errno != EINTR) { perror("poll"); break; }

        for (int k = 0; r > 0 && k < n; k++) {
            if (!(pfds[k].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            if (idx[k] == -1) accept_cmd_client(cmd_lfd);
            else if (idx[k] == -2) accept_video_client(vid_lfd);
            else if (idx[k] == -3) accept_http_client(http_lfd);
            else if (idx[k] == -4) read_decoder();
            else if (idx[k] >= 200) {
                if (video_clients[idx[k] - 200].fd == pfds[k].fd) read_video_client(idx[k] - 200);
            }
            else if (idx[k] >= 100) {
                if (http_clients[idx[k] - 100].fd == pfds[k].fd) read_http_client(idx[k] - 100);
            }
            else read_cmd_client(idx[k]);
        }

        if (test_h264) {
            play_test_h264();
        } else {
            handle_vanilla_events();
        }

        // Every 30 seconds while connected: how many pictures came and went,
        // so that a log shows when the Wi-Fi link gets slow.
        if (state == STATE_CONNECTED && !test_h264) {
            double t = now_seconds();
            if (t - stats_since >= 30) {
                log_line("last %.0f s: %lu frames from the Wii U (%.1f a second), %lu JPEG pictures sent, ffmpeg %s",
                    t - stats_since, frames_since_connect - stats_frames, (frames_since_connect - stats_frames) / (t - stats_since),
                    jpegs_sent - stats_jpegs, decoder_pid >= 0 ? "running" : "off");
                stats_since = t;
                stats_frames = frames_since_connect;
                stats_jpegs = jpegs_sent;
            }
        }
    }

    fprintf(stderr, "shutting down\n");
    stop_vanilla();
    close_all_http_clients();
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (cmd_clients[i].fd >= 0) close(cmd_clients[i].fd);
        if (video_clients[i].fd >= 0) close(video_clients[i].fd);
    }
    close(cmd_lfd);
    close(vid_lfd);
    close(http_lfd);
    return 0;
}
