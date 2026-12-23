/*  AIPlaysAll Model Memory: the working memory of the AI models
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A model (reading text, looking at the screen of Pokemon GO) needs memory for
 *  what goes from one layer to the next: 20 to 100 MB for one look, in some
 *  hundreds of blocks. ONNX Runtime has two ways to get it, and both cost much:
 *
 *    - An arena for each model, that keeps the most it ever needed: the four
 *      models of the Pokemon GO bot held 170 MB, though only one works at a time.
 *      With the text models, whose picture has another size each time, it grew by
 *      1 GB an hour.
 *    - No arena: each block is asked of Windows and given back at once. Windows
 *      clears every page of a new block first, for 400 MB with each line of text
 *      that is read. Reading a line took three times as long as it had to.
 *
 *  Here all models share one set of blocks. A block that is given back stays for
 *  the next layer or the next model that wants about that size, and goes back to
 *  Windows when nobody wanted it for a few seconds.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ModelMemory_H
#define PokemonAutomation_AIPlaysAll_ModelMemory_H

#include <stddef.h>
#include <stdint.h>
#include <chrono>
#include <mutex>
#include <vector>

namespace Ort{
    struct Env;
    struct SessionOptions;
}

namespace PokemonAutomation{
namespace AIPlaysAll{


class ModelMemory{
public:
    //  A block that nobody wanted for this long goes back to Windows.
    static constexpr std::chrono::milliseconds UNUSED{5000};

    ModelMemory() = default;
    ~ModelMemory();
    ModelMemory(const ModelMemory&) = delete;
    ModelMemory& operator=(const ModelMemory&) = delete;

    //  The one that all models use.
    static ModelMemory& instance();

    //  "bytes" of memory at an address that is a multiple of 64. Null: there is
    //  no memory left.
    void* take(size_t bytes) noexcept;
    void give_back(void* memory) noexcept;

    //  Gives the blocks back to Windows that nobody used for this long.
    void trim(std::chrono::milliseconds unused = std::chrono::milliseconds(0)) noexcept;

    struct Stats{
        size_t in_use = 0;          //  bytes of the large blocks that a model has now
        size_t kept = 0;            //  bytes of the large blocks that wait for the next one
        uint64_t made = 0;          //  how many large blocks were asked of Windows
        uint64_t used_again = 0;    //  how many times a large block was there already
    };
    Stats stats() const noexcept;

private:
    struct Block;
    Block* find(size_t size) noexcept;
    void trim_locked(std::chrono::steady_clock::time_point before, std::vector<Block*>& gone) noexcept;

    mutable std::mutex m_lock;
    std::vector<Block*> m_kept;
    std::chrono::steady_clock::time_point m_trimmed{};
    Stats m_stats;
};


//  Makes the shared memory known to ONNX Runtime (once, for its one environment).
void share_model_memory(Ort::Env& env);
//  A model that is loaded with these options, after that, uses it. When ONNX
//  Runtime did not take it: no arena, each block from Windows and back.
//  "one_size": its picture has the same size every time. Where everything goes is
//  planned at the first look then, and each look after it asks for one block: half
//  of what all the blocks are that are made one by one.
void use_shared_model_memory(Ort::SessionOptions& options, bool one_size = false);


}
}
#endif
