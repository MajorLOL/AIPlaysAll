/*  AIPlaysAll Reset Pictures: a picture of every reset of a shiny hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdio>
#include <exception>
#include <system_error>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  Wide enough to see the shiny star of a summary, small enough to keep
//  thousands.
constexpr size_t PICTURE_WIDTH = 960;
//  The page is written again after this many new pictures, and at the end.
constexpr size_t PAGE_EVERY = 25;

}


ResetPicturesOption::ResetPicturesOption()
    : ResetPicturesOption(
        "<b>Picture of Every Reset:</b><br>How many pictures to keep, one of each look for a shiny, to check "
        "afterwards that none was missed. The oldest go first; 0 keeps none. They are in "
        "Screenshots/ResetPictures, with a page (index.html) that shows them all."
    )
{}
ResetPicturesOption::ResetPicturesOption(std::string label)
    : SimpleIntegerOption<uint16_t>(
        std::move(label),
        LockMode::UNLOCK_WHILE_RUNNING,
        5000, 0, 50000
    )
{}


namespace{

//  "14:05:09" from "20261222-140509123456".
std::string clock_text(const std::string& stamp){
    const size_t dash = stamp.find('-');
    if (dash == std::string::npos || stamp.size() < dash + 7){
        return stamp;
    }
    return stamp.substr(dash + 1, 2) + ":" + stamp.substr(dash + 3, 2) + ":" + stamp.substr(dash + 5, 2);
}

}


std::string reset_picture_name(uint64_t number){
    char name[32];
    std::snprintf(name, sizeof(name), "%06llu.jpg", (unsigned long long)number);
    return name;
}


ResetPictures::~ResetPictures(){
    if (m_since_page > 0){
        write_page();
    }
}
ResetPictures::ResetPictures(Logger& logger, const std::string& program, const ResetPicturesOption& keep)
    : m_logger(logger)
    , m_folder(SCREENSHOTS_PATH() + "ResetPictures/" + program + "-" + now_to_filestring() + "/")
    , m_option(&keep)
    , m_keep(0)
{}
ResetPictures::ResetPictures(Logger& logger, std::string folder, size_t keep)
    : m_logger(logger)
    , m_folder(std::move(folder))
    , m_option(nullptr)
    , m_keep(keep)
{}

size_t ResetPictures::keep() const{
    return m_option == nullptr ? m_keep : (size_t)(uint16_t)*m_option;
}

void ResetPictures::add(const ImageViewRGB32& screen) noexcept{
    try{
        add_picture(screen);
    }catch (const std::exception& e){
        if (!m_failed){
            m_logger.log(std::string("No picture of this reset: ") + e.what(), COLOR_ORANGE);
        }
        m_failed = true;
    }catch (...){
        m_failed = true;
    }
}

void ResetPictures::add_picture(const ImageViewRGB32& screen){
    //  Counted also when nothing is kept, so the number is the number of the
    //  look, whenever the option is changed.
    m_count++;
    const size_t limit = keep();
    if (limit == 0 || !screen){
        return;
    }

    const std::string name = reset_picture_name(m_count);
    bool saved;
    if (screen.width() > PICTURE_WIDTH){
        const size_t height = std::max<size_t>(1, screen.height() * PICTURE_WIDTH / screen.width());
        saved = screen.scale_to(PICTURE_WIDTH, height).save(m_folder + name);
    }else{
        saved = screen.save(m_folder + name);
    }
    if (!saved){
        //  Once is enough: a full disk would fill the log as well.
        if (!m_failed){
            m_logger.log("The picture of this reset could not be saved in " + m_folder, COLOR_ORANGE);
        }
        m_failed = true;
        return;
    }
    m_failed = false;
    if (m_pictures.empty()){
        m_logger.log("A picture of every reset is kept in " + m_folder, COLOR_BLUE);
    }
    m_pictures.push_back({name, clock_text(now_to_filestring())});

    while (m_pictures.size() > limit){
        Filesystem::remove_no_throw(Filesystem::Path(m_folder + m_pictures.front().file));
        m_pictures.pop_front();
    }

    m_since_page++;
    if (m_since_page >= PAGE_EVERY || m_count == 1){
        write_page();
    }
}

void ResetPictures::write_page() noexcept{
    try{
        std::string page =
            "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><title>Reset pictures</title>\n"
            "<style>\n"
            "body{background:#14171c;color:#dde3ea;font-family:sans-serif;margin:16px}\n"
            "main{display:grid;grid-template-columns:repeat(auto-fill,minmax(300px,1fr));gap:10px}\n"
            "figure{margin:0}\n"
            "img{width:100%;aspect-ratio:16/9;object-fit:contain;background:#000}\n"
            "figcaption{font-size:13px}\n"
            "a{color:inherit}\n"
            "</style></head><body>\n"
            "<h1>Reset pictures</h1>\n"
            "<p>" + std::to_string(m_pictures.size()) + " kept of " + std::to_string(m_count) +
            ", the newest first. Click one to see it larger.</p>\n<main>\n";
        for (auto it = m_pictures.rbegin(); it != m_pictures.rend(); ++it){
            page += "<figure><a href=\"" + it->file + "\"><img loading=\"lazy\" src=\"" + it->file +
                "\" alt=\"\"></a><figcaption>" + it->file.substr(0, it->file.find('.')) + " &middot; " +
                it->time + "</figcaption></figure>\n";
        }
        page += "</main></body></html>\n";

        FileIO file(Filesystem::Path(m_folder + "index.html"), FileMode::WRITE | FileMode::BINARY);
        if (file.is_open()){
            file.write(page);
            m_since_page = 0;
        }
    }catch (...){
        //  The pictures are there without it. The next one tries again.
    }
}



namespace{

class Test_ResetPictures : public UnitTest{
public:
    Test_ResetPictures()
        : UnitTest("AIPlaysAll::ResetPictures - a picture of every reset, the oldest go first")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        check(reset_picture_name(7) == "000007.jpg", "the name of picture 7: " + reset_picture_name(7));
        check(reset_picture_name(1234567) == "1234567.jpg", "a million and more still has a name");
        check(clock_text("20261222-140509123456") == "14:05:09", "the clock: " + clock_text("20261222-140509123456"));
        check(clock_text("odd") == "odd", "a time of another form stays as it is");

        const std::string folder = UNIT_TEST_DEBUG_PATH() + "ResetPictures-" + now_to_filestring() + "/";
        const Filesystem::Path path(folder);
        auto there = [&](const std::string& name){
            return Filesystem::exists(Filesystem::Path(folder + name));
        };
        ImageRGB32 screen(1920, 1080);
        screen.fill(0xff306090);
        {
            ResetPictures none(logger, folder, 0);
            none.add(screen);
        }
        check(!Filesystem::exists(path), "with 0 to keep there is no folder");
        {
            ResetPictures pictures(logger, folder, 3);
            for (int c = 0; c < 5; c++){
                pictures.add(screen);
            }
            pictures.add(ImageViewRGB32());
            check(!there("000001.jpg") && !there("000002.jpg"), "the oldest two are gone");
            check(there("000003.jpg") && there("000005.jpg"), "the newest three are there");
            check(!there("000006.jpg"), "no picture without a screen");
        }
        std::string page;
        check(file_to_string(folder + "index.html", page), "the page is there");
        check(page.find("3 kept of 6") != std::string::npos, "the page says how many");
        check(page.find("000002.jpg") == std::string::npos, "the page has no picture that is gone");
        const size_t newest = page.find("000005.jpg");
        const size_t oldest = page.find("000003.jpg");
        check(newest != std::string::npos && oldest != std::string::npos && newest < oldest, "the newest comes first");
        const ImageRGB32 small(folder + "000005.jpg");
        check(small.width() == 960 && small.height() == 540, "the picture is made smaller");
        std::error_code error;
        Filesystem::remove_all(path, error);

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_ResetPictures(UnitTestDatabase& database){
    database.add<Test_ResetPictures>();
}


}
}
