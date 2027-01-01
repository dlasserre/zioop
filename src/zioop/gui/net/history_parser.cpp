#include <nlohmann/json.hpp>

#include "zioop/gui/net/history_parser.hpp"

import std;

namespace gui::net {
    namespace {
        template<typename T>
        std::optional<T> readOptional(const nlohmann::json &object, const char *key) {
            const auto field = object.find(key);
            return field == object.end() || field->is_null() ? std::nullopt : std::optional{field->template get<T>()};
        }
    }

    scene::HistoryBatch parseHistory(const nlohmann::json &response) {
        scene::HistoryBatch batch;
        batch.agentId = response.at("agentId").get<std::size_t>();
        batch.now = response.at("now").get<std::int64_t>();
        for (const auto &entry: response.at("actions")) {
            const auto &position = entry.at("position");
            const auto name = entry.at("type").get<std::string>();
            batch.actions.push_back({
                .id = entry.at("id").get<std::size_t>(),
                .type = scene::parseActionType(name),
                .name = name,
                .at = entry.at("at").get<std::int64_t>(),
                .x = position.at("x").get<std::size_t>(),
                .y = position.at("y").get<std::size_t>(),
                .success = entry.at("success").get<bool>(),
                .targetId = readOptional<std::size_t>(entry, "targetId"),
                .resource = readOptional<int>(entry, "resource"),
                .direction = readOptional<int>(entry, "direction"),
                .message = readOptional<std::string>(entry, "message").value_or("")
            });
        }
        return batch;
    }
}
