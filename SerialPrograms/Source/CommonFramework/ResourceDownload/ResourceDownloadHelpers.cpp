/*  Resource Download Helpers
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <iostream>
#include <map>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "ResourceDownloadHelpers.h"

//using std::cout;
//using std::endl;

namespace PokemonAutomation{


//  AIPlaysAll: a size or version written as a number with a fraction of zero
//  (88030990.0, as PowerShell's Measure-Object writes it) is taken as the
//  whole number it is. Before, such a number made the whole list empty, and
//  every program that needs a resource failed to load with "Invalid resource
//  in descriptor" (v0.2.0.30 and 31).
static int64_t whole_number_throw(const JsonObject& obj, const std::string& key){
    const JsonValue& value = obj.get_value_throw(key);
    if (value.is_integer()){
        return value.to_integer_throw();
    }
    const double number = value.to_double_throw();
    if (number < 0 || number > 9.0e15 || number != (double)(int64_t)number){
        throw ParseException("Not a whole number: " + key);
    }
    return (int64_t)number;
}

std::vector<DownloadedResourceMetadata> deserialize_resource_list_json(const JsonValue& json){
    std::vector<DownloadedResourceMetadata> resources;

    const JsonArray* resource_list = nullptr;
    try{
        const JsonObject& obj = json.to_object_throw();
        resource_list = &obj.get_array_throw("ResourceList");
    }catch (ParseException&){
        std::cerr << "JSON parsing error. Given JSON file doesn't match the expected format." << std::endl;
        return std::vector<DownloadedResourceMetadata>();
    }

    //  AIPlaysAll: an entry that cannot be read is left out on its own; the
    //  others stay (before, one such entry emptied the whole list).
    for (const JsonValue& resource_val : *resource_list){
        try{
            const JsonObject& resource_obj = resource_val.to_object_throw();

            std::string resource_name = resource_obj.get_string_throw("ResourceName");
            std::optional<uint16_t> version_num = (uint16_t)whole_number_throw(resource_obj, "Version");
            size_t compressed_bytes = (size_t)whole_number_throw(resource_obj, "CompressedBytes");
            size_t decompressed_bytes = (size_t)whole_number_throw(resource_obj, "DecompressedBytes");
            std::string url = resource_obj.get_string_throw("URL");
            std::string sha256 = resource_obj.get_string_throw("SHA256");
            //  "ClaudeGG" is the name of the flag in lists from before the rename.
            bool self_hosted = resource_obj.get_boolean_default("AIPlaysAll", resource_obj.get_boolean_default("ClaudeGG", false));

            DownloadedResourceMetadata resource = {
                resource_name,
                version_num,
                compressed_bytes,
                decompressed_bytes,
                url,
                sha256,
                self_hosted
            };

            resources.emplace_back(std::move(resource));
        }catch (ParseException& e){
            std::cerr << "An entry of the resource list could not be read and is left out: " << e.message() << std::endl;
        }
    }

    return resources;
}


const std::vector<DownloadedResourceMetadata>& expected_resource_download_list(){
    // cout << "expected_resource_download_list" << endl;
    static std::vector<DownloadedResourceMetadata> expected_resources = deserialize_resource_list_json(
        load_json_file(RESOURCE_PATH() + "ResourceDownloadList.json")
    );

    return expected_resources;
}



std::optional<uint16_t> get_resource_version_num(Filesystem::Path folder_path){
    try{
        std::string file_name = folder_path.string() + "/version.json";
        const JsonValue& json = load_json_file(file_name);

        const JsonObject& obj = json.to_object_throw();
        uint16_t version_num = (uint16_t)obj.get_integer_throw("version");
        return version_num;
    }catch(...){
        std::cerr << "Unable to determine the version number from version.json." << std::endl;
        return std::nullopt;
    }

}

ResourceVersionStatus compare_version_num(uint16_t expected_version_num, std::optional<uint16_t> current_version_num){
    if (!current_version_num.has_value()){
        return ResourceVersionStatus::NOT_APPLICABLE;
    }

    if (current_version_num < expected_version_num){
        return ResourceVersionStatus::OUTDATED;
    }else if (current_version_num == expected_version_num){
        return ResourceVersionStatus::CURRENT;
    }else{ // current > expected
        return ResourceVersionStatus::FUTURE_VERSION;
    }
}

ResourceVersionInfo get_local_version_info(const std::string& target_resource_slug){
    DownloadedResourceMetadata expected_resource = get_expected_resource_metadata_from_resource_slug(target_resource_slug);
    uint16_t expected_version_num = expected_resource.version_num.value();

    Filesystem::Path filepath{DOWNLOADED_RESOURCE_PATH() + expected_resource.resource_name};
    bool is_downloaded = std::filesystem::is_directory(filepath);
    std::optional<uint16_t> current_version_num;  // default nullopt
    if (is_downloaded){
        current_version_num = get_resource_version_num(filepath);
    }

    ResourceVersionStatus version_status = compare_version_num(expected_version_num, current_version_num);

    return ResourceVersionInfo{
        .is_downloaded = is_downloaded,
        .version_status = version_status,
        .current_version_num = current_version_num
    };
}


DownloadedResourceMetadata get_resource_metadata_from_resource_type(
    const std::string& target_resource_slug,
    const std::vector<DownloadedResourceMetadata>& resource_list
){

    for (uint16_t index = 0; index < resource_list.size(); index++){
        const DownloadedResourceMetadata& metadata = resource_list[index];
        if (metadata.resource_name == target_resource_slug){
            return metadata;
        }
    }

    Logger& logger = global_logger_tagged();
    throw_and_log<OperationFailedException>(logger, ErrorReportMode::NO_ERROR_REPORT, 
        "get_resource_metadata_from_resource_type: Unable to find target_resource_slug within resource_list.");
}



DownloadedResourceMetadata get_expected_resource_metadata_from_resource_slug(const std::string& target_resource_slug){
    try{
        return get_resource_metadata_from_resource_type(target_resource_slug, expected_resource_download_list());
    }catch(OperationFailedException&){
        throw InternalProgramError(
            nullptr,
            PA_CURRENT_FUNCTION,
            "get_expected_resource_metadata_from_resource_slug: Unable to find target_resource_slug within resource_list. This shouldn't happen."
        );
    }
}


const std::unordered_set<std::string>& all_resource_names(){
    static std::unordered_set<std::string> names = [](){
        std::unordered_set<std::string> resource_names;
        for (const DownloadedResourceMetadata& resource : expected_resource_download_list()){
            resource_names.insert(resource.resource_name);
        }
        return resource_names;
    }();

    return names;


}




JsonValue fetch_resource_download_list_json_from_remote(){
    Logger& logger = global_logger_tagged();
    JsonValue json = 
        FileDownloader::download_json_file(
            logger,
            "https://raw.githubusercontent.com/PokemonAutomation/Packages/refs/heads/master/Resources/ResourceDownloadList.json"
        );
    
    return json;
}


const JsonValue& remote_resource_download_list_json(){
    static const JsonValue json = fetch_resource_download_list_json_from_remote();

    return json;
}

const std::vector<DownloadedResourceMetadata>& remote_resource_download_list(){
    // cout << "remote_resource_download_list" << endl;
    static std::vector<DownloadedResourceMetadata> remote_resources = deserialize_resource_list_json(remote_resource_download_list_json());

    return remote_resources;
}

DownloadedResourceMetadata get_remote_resource_metadata_from_resource_slug(const std::string& target_resource_slug){
    Logger& logger = global_logger_tagged();

    //  A resource that AIPlaysAll hosts itself: the list in the package has all
    //  there is to know (and the SHA-256 that the download is checked with).
    if (all_resource_names().contains(target_resource_slug)){
        DownloadedResourceMetadata local = get_expected_resource_metadata_from_resource_slug(target_resource_slug);
        if (local.self_hosted){
            return local;
        }
    }

    std::vector<DownloadedResourceMetadata> remote_resources;

    // Step 1: Attempt to fetch the list of available downloads
    try{
        remote_resources = remote_resource_download_list();
    }catch(OperationFailedException&){
        std::cerr << "get_remote_resource_metadata_from_resource_slug: Error" << std::endl;
        throw_and_log<OperationFailedException>(logger, ErrorReportMode::NO_ERROR_REPORT, 
            "Error: Download failed. Failed to fetch the list of available downloads. Check your internet connection.");
    }

    // Step 2: Attempt to extract metadata for the specific slug
    try{
        return get_resource_metadata_from_resource_type(target_resource_slug, remote_resources);
    }catch(OperationFailedException&){
        std::cerr << "get_remote_resource_metadata_from_resource_slug: Error" << std::endl;
        throw_and_log<OperationFailedException>(logger, ErrorReportMode::NO_ERROR_REPORT, 
            "get_remote_resource_metadata_from_resource_slug: Unable to find " + target_resource_slug + " within resource_list. "
            "Likely caused by resource being no longer available for download. We recommend updating the Computer Control program.");
    }
}


static Mutex& last_error_lock(){
    static Mutex lock;
    return lock;
}
static std::map<std::string, std::string>& last_errors(){
    static std::map<std::string, std::string> errors;
    return errors;
}
void set_last_resource_download_error(const std::string& resource_slug, const std::string& reason){
    std::lock_guard<Mutex> lg(last_error_lock());
    last_errors()[resource_slug] = reason;
}
std::string last_resource_download_error(const std::string& resource_slug){
    std::lock_guard<Mutex> lg(last_error_lock());
    auto iter = last_errors().find(resource_slug);
    return iter == last_errors().end() ? std::string() : iter->second;
}


std::string resource_download_failed_message(const std::string& resource_slug, const std::string& reason){
    std::string what;
    if (resource_slug == "PaddleOCRDetection"){
        what = "the model that finds where text is on the screen (PaddleOCRDetection), which programs that read several lines of text need";
    }else if (resource_slug == "PaddleOCRChineseJapanese"){
        what = "the model that reads Japanese and Chinese text (PaddleOCRChineseJapanese)";
    }else{
        what = "the resource " + resource_slug;
    }
    std::string size;
    std::string url;
    if (all_resource_names().contains(resource_slug)){
        DownloadedResourceMetadata metadata = get_expected_resource_metadata_from_resource_slug(resource_slug);
        size = " (" + std::to_string((metadata.size_compressed_bytes + 500000) / 1000000) + " MB)";
        url = metadata.url;
    }
    std::string message = "AIPlaysAll could not download " + what + size + ".";
    if (!reason.empty()){
        message += "\n\nWhat went wrong: " + reason;
    }
    message +=
        "\n\nCheck that this computer is online and has enough free disk space, then start the program again. "
        "You can also download it yourself under Settings, in the list of resources to download.";
    if (!url.empty()){
        message +=
            "\n\nOr by hand: download " + url + " and unpack the zip into the folder " +
            DOWNLOADED_RESOURCE_PATH() + resource_slug + ".";
    }
    return message;
}


}
