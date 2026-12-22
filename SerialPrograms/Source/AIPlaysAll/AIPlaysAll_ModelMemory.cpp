/*  AIPlaysAll Model Memory: the working memory of the AI models
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <new>
#include <string>
#include <onnxruntime_cxx_api.h>
#include <onnxruntime_session_options_config_keys.h>
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_ModelMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr size_t ALIGNMENT = 64;                //  ONNX Runtime asks this of every block (AVX512)
constexpr size_t PAGE = 4096;
//  Under this a block comes from the heap, which keeps small blocks itself.
constexpr size_t LARGE = 64 * 1024;
constexpr std::chrono::milliseconds LOOK_EVERY(1000);

//  Eight sizes between one power of two and the next: the blocks of two pictures
//  that are almost as large fit each other, for at most an eighth more memory.
size_t rounded(size_t bytes){
    size_t step = PAGE;
    while (step * 8 < bytes){
        step *= 2;
    }
    return (bytes + step - 1) / step * step;
}

}


//  In front of the memory that a model gets.
struct ModelMemory::Block{
    size_t size = 0;                            //  0: a small one, not kept
    std::chrono::steady_clock::time_point last{};
    char filling[ALIGNMENT - sizeof(size_t) - sizeof(std::chrono::steady_clock::time_point)] = {};

    void* memory(){
        return this + 1;
    }
    static Block* of(void* memory){
        return static_cast<Block*>(memory) - 1;
    }
    static Block* make(size_t bytes) noexcept{
        static_assert(sizeof(Block) == ALIGNMENT);
        void* place = ::operator new(sizeof(Block) + bytes, std::align_val_t(ALIGNMENT), std::nothrow);
        return place == nullptr ? nullptr : new (place) Block();
    }
    static void destroy(Block* block) noexcept{
        block->~Block();
        ::operator delete(static_cast<void*>(block), std::align_val_t(ALIGNMENT));
    }
};


ModelMemory& ModelMemory::instance(){
    //  Never destroyed: a model that is unloaded at the very end still gives its blocks back.
    static ModelMemory* memory = new ModelMemory();
    return *memory;
}

ModelMemory::~ModelMemory(){
    trim();
}

//  The smallest block that is large enough, and not more than twice as large.
ModelMemory::Block* ModelMemory::find(size_t size) noexcept{
    size_t best = m_kept.size();
    for (size_t c = 0; c < m_kept.size(); c++){
        const size_t has = m_kept[c]->size;
        if (has >= size && has <= 2 * size && (best == m_kept.size() || has < m_kept[best]->size)){
            best = c;
        }
    }
    if (best == m_kept.size()){
        return nullptr;
    }
    Block* block = m_kept[best];
    m_kept[best] = m_kept.back();
    m_kept.pop_back();
    m_stats.kept -= block->size;
    m_stats.used_again++;
    return block;
}

void* ModelMemory::take(size_t bytes) noexcept{
    if (bytes < LARGE){
        Block* block = Block::make(bytes);
        return block == nullptr ? nullptr : block->memory();
    }
    const size_t size = rounded(bytes);
    {
        std::lock_guard<std::mutex> lock(m_lock);
        Block* block = find(size);
        if (block != nullptr){
            m_stats.in_use += block->size;
            return block->memory();
        }
    }
    Block* block = Block::make(size);
    if (block == nullptr){
        //  Perhaps with what is kept here.
        trim();
        block = Block::make(size);
        if (block == nullptr){
            return nullptr;
        }
    }
    block->size = size;
    std::lock_guard<std::mutex> lock(m_lock);
    m_stats.in_use += size;
    m_stats.made++;
    return block->memory();
}

void ModelMemory::give_back(void* memory) noexcept{
    if (memory == nullptr){
        return;
    }
    Block* block = Block::of(memory);
    if (block->size == 0){
        Block::destroy(block);
        return;
    }
    std::vector<Block*> gone;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_stats.in_use -= block->size;
        const auto now = std::chrono::steady_clock::now();
        block->last = now;
        try{
            m_kept.push_back(block);
            m_stats.kept += block->size;
            block = nullptr;
        }catch (const std::bad_alloc&){}
        if (now - m_trimmed >= LOOK_EVERY){
            m_trimmed = now;
            trim_locked(now - UNUSED, gone);
        }
    }
    if (block != nullptr){
        Block::destroy(block);
    }
    for (Block* old : gone){
        Block::destroy(old);
    }
}

void ModelMemory::trim_locked(std::chrono::steady_clock::time_point before, std::vector<Block*>& gone) noexcept{
    try{
        gone.reserve(m_kept.size());
    }catch (const std::bad_alloc&){
        return;
    }
    for (size_t c = 0; c < m_kept.size();){
        if (m_kept[c]->last > before){
            c++;
            continue;
        }
        m_stats.kept -= m_kept[c]->size;
        gone.push_back(m_kept[c]);
        m_kept[c] = m_kept.back();
        m_kept.pop_back();
    }
}

void ModelMemory::trim(std::chrono::milliseconds unused) noexcept{
    std::vector<Block*> gone;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        trim_locked(std::chrono::steady_clock::now() - unused, gone);
    }
    for (Block* block : gone){
        Block::destroy(block);
    }
}

ModelMemory::Stats ModelMemory::stats() const noexcept{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_stats;
}


namespace{

//  ONNX Runtime's view of it.
struct SharedAllocator : public OrtAllocator{
    Ort::MemoryInfo info;

    SharedAllocator()
        : OrtAllocator{}
        , info(Ort::MemoryInfo::CreateCpu(OrtDeviceAllocator, OrtMemTypeDefault))
    {
        version = ORT_API_VERSION;
        Alloc = [](OrtAllocator*, size_t bytes) -> void*{
            return ModelMemory::instance().take(bytes);
        };
        Free = [](OrtAllocator*, void* memory){
            ModelMemory::instance().give_back(memory);
        };
        Info = [](const OrtAllocator* self) -> const OrtMemoryInfo*{
            return static_cast<const SharedAllocator*>(self)->info;
        };
        Reserve = Alloc;
    }
};

std::atomic<bool> g_shared{false};

}

void share_model_memory(Ort::Env& env){
    try{
        static SharedAllocator* allocator = new SharedAllocator();      //  (as long as the environment: until the program ends)
        Ort::ThrowOnError(Ort::GetApi().RegisterAllocator(env, allocator));
        g_shared = true;
    }catch (const Ort::Exception& e){
        global_logger_tagged().log(std::string("The AI models do not share their memory: ") + e.what());
    }
}

void use_shared_model_memory(Ort::SessionOptions& options, bool one_size){
    if (g_shared){
        options.AddConfigEntry(kOrtSessionOptionsConfigUseEnvAllocators, "1");
    }else{
        options.DisableCpuMemArena();
    }
    //  A memory pattern asks for all blocks of a picture's size in one piece, and
    //  is kept for each size: nothing for text, whose size is another each time.
    if (one_size){
        options.EnableMemPattern();
    }else{
        options.DisableMemPattern();
    }
}


}
}
