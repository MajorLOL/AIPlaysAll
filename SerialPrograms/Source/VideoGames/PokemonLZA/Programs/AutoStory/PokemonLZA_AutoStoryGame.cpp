/*  PokemonLZA AutoStory - Story game
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_AutoStoryStarts.h"
#include "PokemonLZA_AutoStoryPlan.h"
#include "PokemonLZA_AutoStoryGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

//  01.01's first step waits for the platform; a new game has no save to check.
bool first_step_checks_start(const Pokemon::StoryCheckpoint& checkpoint){
    return checkpoint_first_action(checkpoint) == action_name(PlzaAction::WAIT_FOR_PLATFORM) || checkpoint_starts_without_save(checkpoint);
}


//  "[Boundary] <id> start: <pinned>": what pins the start ("pinned by
//  minimap", "unchecked"), the evidence for which start checks a run needs.
void log_start_boundary(PlzaBackend& backend, std::string_view id, std::string_view pinned){
    backend.log(std::format("[Boundary] {} start: {}", id, pinned));
}

} // namespace


Pokemon::StoryGame plza_story_game(const MarkedCheckpoints& marked, AutosaveSightings& sightings){
    return Pokemon::StoryGame{.save = autosave_policy(marked, sightings)};
}

std::optional<Pokemon::StoryFailure> load_checkpoint_start(Pokemon::StoryGame& game, PlzaBackend& backend, const Pokemon::StoryCheckpoint& checkpoint){
    if (!game.reload){
        return Pokemon::StoryFailure{.code = "no_reload", .detail = "this game has no reload"};
    }
    backend.log(std::format("[Save] {}: loading the latest save", checkpoint.id));
    if (!game.reload(backend, checkpoint)){
        return Pokemon::StoryFailure{.code = "reload_failed", .detail = "the reload is at no checkpoint's start"};
    }
    return std::nullopt;
}

namespace{

//  What run_plza_checkpoints()'s steps between two checkpoints (the chain)
//  share. These steps serve only that run: split up to keep each short.
struct CheckpointRun{
    Pokemon::StoryGame& game;
    PlzaBackend& backend;
    CheckpointRunOptions& options;
    AutosaveSightings& sightings;
};

std::optional<Pokemon::StoryFailure> check_live_start(CheckpointRun& run, const Pokemon::StoryCheckpoint& checkpoint, bool seen){
    PlzaBackend& backend = run.backend;
    CheckpointRunOptions& options = run.options;
    const CheckpointStart* start = find_start(options.starts, checkpoint.id);
    if (start == nullptr || !options.read_start){
        backend.log(std::format(
            "[Checkpoint] {}: START UNCHECKED: {}; on from the live screen (autosave before it {})",
            checkpoint.id, start == nullptr ? "its plan names no start signature" : "nothing reads the screen", seen ? "seen" : "not seen"
        ));
        log_start_boundary(backend, checkpoint.id, seen ? "pinned by sighting" : "unchecked");
        return std::nullopt;
    }
    const StartSignature read = options.read_start(start->signature);
    const std::string screen = std::format("the screen reads ({}), its start is ({})", to_string(read), to_string(start->signature));
    if (start_confirmed(start->signature, read)){
        backend.log(std::format("[Checkpoint] {}: START CHECKED: {}; on from the live screen", checkpoint.id, screen));
        log_start_boundary(backend, checkpoint.id, "pinned by minimap");
        return std::nullopt;
    }
    backend.log(std::format("[Checkpoint] {}: START CHECK FAILED: {}; nothing run from there", checkpoint.id, screen));
    return Pokemon::StoryFailure{.code = "chain_off_start", .detail = std::format("the run is not at {}'s start: {}", checkpoint.id, screen)};
}

//  `seen`: whether the checkpoint before's autosave showed.
std::optional<Pokemon::StoryFailure> check_chain_start(CheckpointRun& run, const Pokemon::StoryCheckpoint& checkpoint, bool seen){
    if (first_step_checks_start(checkpoint)){
        run.backend.log(std::format("[Checkpoint] {}: start check passed; on from the live screen", checkpoint.id));
        log_start_boundary(run.backend, checkpoint.id, "pinned by its first step");
        return std::nullopt;
    }
    return check_live_start(run, checkpoint, seen);
}

std::optional<Pokemon::StoryFailure> reload_into(
    CheckpointRun& run, const Pokemon::StoryCheckpoint& previous, const Pokemon::StoryCheckpoint& checkpoint
){
    PlzaBackend& backend = run.backend;
    CheckpointRunOptions& options = run.options;
    backend.log(std::format(
        "[Checkpoint] {}: reloads its start save when chained, whether or not {}'s autosave showed at its end ({})",
        checkpoint.id, previous.id, run.sightings.last_end_seen() ? "seen" : "not seen"
    ));
    const std::optional<Pokemon::StoryFailure> control = check_can_walk(backend, std::format("the reload into {}", checkpoint.id));
    if (control){
        backend.log(std::format("[Checkpoint] {}: control never came back after {}: no reload", checkpoint.id, previous.id));
        return control;
    }
    backend.log(std::format("[Checkpoint] {}: control is back after {}'s last scene; reloading the latest save", checkpoint.id, previous.id));
    const std::optional<Pokemon::StoryFailure> loaded = load_checkpoint_start(run.game, backend, checkpoint);
    if (loaded){
        return loaded;
    }
    const CheckpointStart* start = find_start(options.starts, checkpoint.id);
    if (start == nullptr || !options.read_start){
        const std::string why = start == nullptr ? "its plan names no start signature" : "nothing reads the screen";
        backend.log(std::format("[Checkpoint] {}: where the reload landed is not checked ({}); nothing pressed after the reload", checkpoint.id, why));
        return Pokemon::StoryFailure{.code = "reload_unchecked", .detail = std::format(
            "{}: where the reload landed is not checked: {}; nothing pressed after the reload", checkpoint.id, why
        )};
    }
    const StartSignature read = options.read_start(start->signature);
    if (!checkpoint_at(std::span<const Pokemon::StoryCheckpoint>(&checkpoint, 1), std::span<const CheckpointStart>(start, 1), /*asked=*/0, read)){
        const std::string where = std::format(
            "the screen reads ({}), the start is ({}); nothing pressed after the reload", to_string(read), to_string(start->signature)
        );
        backend.log(std::format("[Checkpoint] {}: the reload landed somewhere other than its start: {}", checkpoint.id, where));
        return Pokemon::StoryFailure{.code = "reload_off_start", .detail = std::format(
            "the reload into {} landed somewhere other than its start: {}", checkpoint.id, where
        )};
    }
    backend.log(std::format("[Checkpoint] {}: the reload landed at its start ({})", checkpoint.id, to_string(read)));
    log_start_boundary(backend, checkpoint.id, "pinned by minimap");
    return std::nullopt;
}

//  A reload starts a fresh `state`.
std::optional<Pokemon::StoryFailure> chain_into(
    CheckpointRun& run, const Pokemon::StoryCheckpoint& previous, const Pokemon::StoryCheckpoint& checkpoint, Pokemon::RunState& state
){
    if (!run.options.reload_when_chained.contains(checkpoint.id)){
        return check_chain_start(run, checkpoint, run.sightings.last_end_seen());
    }
    const std::optional<Pokemon::StoryFailure> loaded = reload_into(run, previous, checkpoint);
    if (!loaded){
        state = Pokemon::RunState{};
    }
    return loaded;
}

//  Where a run of the checkpoints ended: its failure, if any, and the
//  checkpoint whose start the latest save is at (unset: not known).
struct RunEnd{
    std::optional<Pokemon::CheckpointFailure> failure = std::nullopt;
    size_t failed = 0;
    //  Its attempts were made, all of them from the latest save.
    bool tried_from_save = false;
    std::optional<size_t> save = std::nullopt;
};

void tell_saved(CheckpointRun& run, size_t index){
    if (run.options.on_saved){
        run.options.on_saved(index);
    }
}

//  The save after the checkpoint at `index` passed: `save`, unless the game
//  saved in it.
std::optional<size_t> save_after(CheckpointRun& run, size_t index, std::optional<size_t> save){
    if (run.sightings.last_end_seen()){
        tell_saved(run, index + 1);
        return index + 1;
    }
    return run.sightings.last_saved_midway() ? std::nullopt : save;
}

//  The save after the checkpoint failed: in its last step the game saves at
//  the next one's start.
std::optional<size_t> save_after_failure(
    const AutosaveSightings& sightings, const Pokemon::StoryCheckpoint& checkpoint, size_t index, std::optional<size_t> save
){
    const std::optional<std::string>& seen_in = sightings.seen_in();
    if (!seen_in){
        return save;
    }
    return !checkpoint.steps.empty() && checkpoint.steps.back().name == *seen_in ? std::optional<size_t>(index + 1) : std::nullopt;
}

//  Nobody asks for a save at a checkpoint's start once the run is over.
class SaveAtStartWatch{
public:
    explicit SaveAtStartWatch(AutosaveSightings& sightings)
        : m_sightings(sightings)
    {}
    ~SaveAtStartWatch(){
        m_sightings.tell_save_at_start({});
    }
    SaveAtStartWatch(const SaveAtStartWatch&) = delete;
    SaveAtStartWatch& operator=(const SaveAtStartWatch&) = delete;

private:
    AutosaveSightings& m_sightings;
};

//  Runs the checkpoints from `from`, where the game is now. `save`: as RunEnd's.
RunEnd run_from(
    CheckpointRun& run, std::span<Pokemon::StoryCheckpoint> checkpoints, size_t from, std::optional<size_t> save, Pokemon::RunState& state
){
    Pokemon::StoryGame& game = run.game;
    PlzaBackend& backend = run.backend;
    CheckpointRunOptions& options = run.options;
    AutosaveSightings& sightings = run.sightings;
    //  The latest save turns out to be at this checkpoint's start.
    const auto saved_at_start = [&run, &save](size_t index){
        if (save != index){
            save = index;
            tell_saved(run, index);
        }
    };
    const SaveAtStartWatch watch(sightings);
    for (size_t index = from; index < checkpoints.size(); index++){
        Pokemon::StoryCheckpoint& checkpoint = checkpoints[index];
        if (index > from){
            if (std::optional<Pokemon::StoryFailure> chained = chain_into(run, checkpoints[index - 1], checkpoint, state)){
                backend.log(std::format("[Event] {}/0 chain: failed: {}", checkpoint.id, *chained));
                return RunEnd{
                    .failure = Pokemon::CheckpointFailure{.checkpoint_id = checkpoint.id, .failure = std::move(*chained)},
                    .failed = index, .save = save,
                };
            }
            if (options.reload_when_chained.contains(checkpoint.id)){
                saved_at_start(index);
            }
        }
        const bool start_saved = save == index;
        if (options.on_checkpoint){
            options.on_checkpoint(index);
        }
        if (!start_saved && options.attempts_per_checkpoint > 1){
            backend.log(std::format("[Checkpoint] {}: no autosave seen at its start, so no reload if it fails", checkpoint.id));
        }
        sightings.restart();
        sightings.tell_save_at_start([&saved_at_start, index]{ saved_at_start(index); });
        Pokemon::StoryGame retry{
            .save = [&game](PlzaBackend& on, const Pokemon::StoryCheckpoint& passed) -> std::optional<Pokemon::StoryFailure>{
                return game.save ? game.save(on, passed) : std::nullopt;
            },
            .attempts_per_checkpoint = start_saved ? options.attempts_per_checkpoint : 1,
        };
        if (game.reload){
            retry.reload = [&options, index, to_start = reloading_only_to_start(game, sightings)](
                PlzaBackend& on, const Pokemon::StoryCheckpoint& failed
            ) mutable -> std::optional<std::string>{
                const std::optional<std::string> at = to_start(on, failed);
                if (at && options.on_retry){
                    options.on_retry(index);
                }
                return at;
            };
        }
        if (std::optional<Pokemon::CheckpointFailure> failure = Pokemon::run_checkpoints(backend, checkpoints.subspan(index, 1), retry, state)){
            log_moved_save(backend, sightings, checkpoint.id);
            const std::optional<size_t> moved = save_after_failure(sightings, checkpoint, index, save);
            if (moved && moved != save){
                tell_saved(run, *moved);
            }
            save = moved;
            return RunEnd{.failure = std::move(failure), .failed = index, .tried_from_save = start_saved, .save = save};
        }
        save = save_after(run, index, save);
    }
    return RunEnd{.save = save};
}

//  The start the loaded save is at, by the screen: `save`'s own, else the one
//  place up to `asked` that it can be. Nothing when it is no such start.
std::optional<size_t> read_landing(
    CheckpointRun& run, std::span<const Pokemon::StoryCheckpoint> checkpoints, std::optional<size_t> save, size_t asked
){
    const CheckpointStart* own = save ? find_start(run.options.starts, checkpoints[*save].id) : nullptr;
    std::vector<CheckpointStart> places;
    //  Wild Zone 1's starts take a look at the map: not for a save whose
    //  place is known by its autosave alone (03.10: inside the lab).
    StartSignature wanted = own ? own->signature : StartSignature{};
    for (size_t index = 0; index <= asked; index++){
        const CheckpointStart* start = find_start(run.options.starts, checkpoints[index].id);
        if (start == nullptr || !names_one_place(start->signature)){
            continue;
        }
        if (start->signature.wild_zone){
            if (save && own == nullptr){
                continue;
            }
            wanted.wild_zone = true;
        }
        places.push_back(*start);
    }
    if ((own == nullptr && places.empty()) || !run.options.read_start){
        return std::nullopt;
    }
    const StartSignature read = run.options.read_start(wanted);
    std::optional<size_t> at;
    if (own && start_confirmed(own->signature, read)){
        at = save;
    }else{
        at = checkpoint_at(checkpoints, places, asked, read);
    }
    run.backend.log(std::format(
        "[Save] the screen reads ({}): {}", to_string(read), at ? std::format("{}'s start", checkpoints[*at].id) : "no start that is known"
    ));
    return at;
}

//  Loads the latest save after `end`'s failure. Returns the checkpoint it is
//  at the start of: by the screen, or, when that checkpoint names no start
//  signature, by the autosave seen at its start. Nothing: the run stops, and
//  `end.save` is unset when the save loaded and is at no start that is known.
std::optional<size_t> back_to_save(CheckpointRun& run, std::span<const Pokemon::StoryCheckpoint> checkpoints, RunEnd& end){
    PlzaBackend& backend = run.backend;
    const size_t load = end.save.value_or(end.failed);
    if (const std::optional<Pokemon::StoryFailure> loaded = load_checkpoint_start(run.game, backend, checkpoints[load])){
        backend.log(std::format("[Save] back to the latest save failed: {}", *loaded));
        return std::nullopt;
    }
    if (const std::optional<size_t> at = read_landing(run, checkpoints, end.save, std::max(end.failed, load))){
        return at;
    }
    if (end.save && find_start(run.options.starts, checkpoints[*end.save].id) == nullptr){
        backend.log(std::format("[Save] {} names no start signature: on from it by the autosave at its start", checkpoints[*end.save].id));
        return end.save;
    }
    end.save.reset();
    return std::nullopt;
}

//  A failure that going back to the latest save may get past.
bool can_go_back(const RunEnd& end, size_t checkpoints){
    if (end.failure->failure.repeats){
        return false;
    }
    //  Past the last checkpoint: nothing left to run from there.
    if (end.save && *end.save >= checkpoints){
        return false;
    }
    //  A save that showed only during the attempts gives it more of them.
    return !end.tried_from_save || end.save != end.failed;
}

//  The run stops with `end`'s failure.
std::optional<Pokemon::CheckpointFailure> stopped(CheckpointRun& run, RunEnd& end){
    if (!end.save && run.options.on_save_lost){
        run.options.on_save_lost();
    }
    return std::move(end.failure);
}

} // namespace

std::optional<Pokemon::CheckpointFailure> run_plza_checkpoints(
    Pokemon::StoryGame& game, std::span<Pokemon::StoryCheckpoint> checkpoints, CheckpointRunOptions& options,
    PlzaBackend& backend, Pokemon::RunState& state, AutosaveSightings& sightings
){
    CheckpointRun run{.game = game, .backend = backend, .options = options, .sightings = sightings};
    size_t from = 0;
    std::optional<size_t> save = options.first_start_saved ? std::optional<size_t>(0) : std::nullopt;
    //  How often the run went back to the checkpoint at `back_at` or an earlier one.
    size_t back = 0;
    size_t back_at = 0;
    while (true){
        RunEnd end = run_from(run, checkpoints, from, save, state);
        if (!end.failure){
            return std::nullopt;
        }
        if (options.recoveries == 0 || !can_go_back(end, checkpoints.size())){
            return stopped(run, end);
        }
        if (end.save && *end.save > back_at){
            back = 0;
            back_at = *end.save;
        }
        if (back >= options.recoveries){
            backend.log(std::format("[Save] back to the latest save {} times already with no save further: stopping", back));
            return stopped(run, end);
        }
        back++;
        backend.log(std::format(
            "[Save] {} failed ({}): back to the latest save, {} of {}", end.failure->checkpoint_id, end.failure->failure.code, back, options.recoveries
        ));
        if (options.on_recovery){
            options.on_recovery(*end.failure, back);
        }
        const std::optional<size_t> at = back_to_save(run, checkpoints, end);
        if (!at){
            backend.log("[Save] where the latest save is, is not known: nothing is run from it");
            return stopped(run, end);
        }
        backend.log(std::format("[Save] on from {}", checkpoints[*at].id));
        state = Pokemon::RunState{};
        from = *at;
        save = at;
        tell_saved(run, *at);
    }
}

} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
