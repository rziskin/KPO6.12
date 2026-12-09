#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace vyshbuild {

/** Формат id: 32 строчных hex-символа, кодирующих 16 случайных байтов. */
std::string new_id();

bool is_id(std::string_view value);

/** Неверный формат id приводит к ValidationError. */
void require_id(const std::string& value);

/** Метка непустая, без управляющих символов; limit задаётся в байтах. */
void require_label(const std::string& value, const std::string& field, std::size_t limit = 128);

/** Запрещает /, обратную косую черту, ? и # внутри метки задания. */
void require_assignment_id(const std::string& value);

/** Формат времени: YYYY-MM-DDTHH:MM:SSZ. */
std::string utc_now();

/** Экранирует одну JSON-строку для обработчика ошибок, работающего без JSON-библиотеки. */
std::string json_string(std::string_view value);

std::string env_or(const char* name, const std::string& fallback);

/** Допустимы только порты 1..65535; неверное значение приводит к ValidationError. */
int env_port(const char* name, int fallback);

}
