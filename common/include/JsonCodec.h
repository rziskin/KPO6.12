#pragma once

#include "Models.h"
#include <nlohmann/json.hpp>

namespace vyshbuild {

using Json = nlohmann::json;

/** Отсутствующие artifact_id и error представлены в JSON значением null. */
Json to_json_value(const Submission& value);
/** Отрицательный результат проверки всё равно имеет статус completed. */
Json to_json_value(const BuildReport& value);
Json to_json_value(const AnalysisRequest& value);
Json to_json_value(const AssignmentReport& value);
AnalysisRequest analysis_request_from_json(const Json& value);
/** Отклоняет неверные типы полей, идентификаторы и размер отчёта. */
BuildReport report_from_json(const Json& value);

}
