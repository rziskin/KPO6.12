#include "StoreController.h"
#include "HttpErrors.h"
#include "AppErrors.h"
#include "Models.h"

#include <httplib.h>

namespace vyshbuild {

StoreController::StoreController(IFileStorage& storage) : storage_(storage) {}

void StoreController::health(httplib::Response& response) const {
    response.status = 200;
    response.set_content(R"({"status":"ok"})", "application/json");
}

void StoreController::upload(const httplib::Request& request, httplib::Response& response) const {
    if (!request.is_multipart_form_data() || !request.form.has_file("file")) {
        throw MissingFileError();
    }

    const auto& file = request.form.get_file("file");
    if (request.form.get_file_count("file") != 1) {
        throw ValidationError("Exactly one file field is required");
    }
    if (file.content.size() > max_file_size) {
        throw ValidationError("File exceeds 10 MiB");
    }
    const std::string id = storage_.save(file.content);
    response.status = 201;
    response.set_header("Location", "/files/" + id);
    response.set_content(
        "{\"file_id\":\"" + id + "\",\"size\":" + std::to_string(file.content.size()) + "}",
        "application/json");
}

void StoreController::download(const std::string& id, httplib::Response& response) const {
    const std::string content = storage_.load(id);
    response.status = 200;
    response.set_header("Content-Disposition", "attachment; filename=\"" + id + ".bin\"");
    response.set_content(content, "application/octet-stream");
}

}
