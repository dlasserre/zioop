#include <nlohmann/json.hpp>

#include "zioop/gui/net/snapshot_parser.hpp"

import std;

namespace gui::net {
    namespace {
        using nlohmann::json;

        std::size_t readUnsigned(const json &value) {
            if (!value.is_number_integer() || value < 0) {
                throw std::runtime_error("Expected a non-negative integer in GET_MATRIX");
            }
            return value.get<std::size_t>();
        }

        Vector3 placeOf(const std::size_t x, const std::size_t y, const std::size_t subCell, const float height) {
            const auto offset = scene::CELL_OFFSETS[subCell];
            return {
                (static_cast<float>(x) + offset.x) * zioop::CELL_SIZE,
                height,
                (static_cast<float>(y) + offset.y) * zioop::CELL_SIZE
            };
        }

        std::vector<scene::InventoryItem> readItems(const json &entries) {
            std::vector<scene::InventoryItem> items;
            for (const auto &item: entries) {
                items.push_back({
                    .type = item.at("type").get<int>(),
                    .quantity = readUnsigned(item.at("quantity"))
                });
            }
            return items;
        }

        void readStats(scene::AgentView &agent, const json &entry) {
            agent.health = entry.at("health").get<int>();
            if (entry.contains("level")) {
                agent.level = readUnsigned(entry.at("level"));
            }
            agent.maxHealth = entry.contains("maxHealth")
                                  ? entry.at("maxHealth").get<int>()
                                  : 100 + static_cast<int>(std::max<std::size_t>(agent.level, 1) - 1) * 25;
            if (entry.contains("teamId")) {
                agent.teamId = readUnsigned(entry.at("teamId"));
            }
            if (const auto model = entry.find("model"); model != entry.end() && model->is_string()) {
                agent.model = model->get<std::string>();
            }
        }

        void readActivity(scene::AgentView &agent, const json &entry) {
            if (entry.contains("actionCount")) {
                agent.action = entry.at("action").get<std::string>();
                agent.actionCount = readUnsigned(entry.at("actionCount"));
            }
            if (entry.contains("ritual")) {
                agent.ritual = entry.at("ritual").get<bool>();
            }
            if (entry.contains("thinking")) {
                agent.thinking = entry.at("thinking").get<bool>();
            }
            if (const auto look = entry.find("look"); look != entry.end() && look->is_object()) {
                agent.lookDirection = look->at("direction").get<int>();
                agent.lookCount = readUnsigned(look->at("count"));
            }
            if (const auto attack = entry.find("attack"); attack != entry.end() && attack->is_object()) {
                agent.attackTarget = readUnsigned(attack->at("targetId"));
                agent.attackCount = readUnsigned(attack->at("count"));
            }
            if (const auto give = entry.find("give"); give != entry.end() && give->is_object()) {
                agent.give = scene::GiftView{
                    .count = readUnsigned(give->at("count")),
                    .targetId = readUnsigned(give->at("targetId")),
                    .resource = give->at("resource").get<int>()
                };
            }
            if (const auto message = entry.find("message"); message != entry.end() && message->is_string()) {
                agent.message = message->get<std::string>();
            }
        }

        void readInventory(scene::AgentView &agent, const json &entry) {
            const auto inventory = entry.find("inventory");
            if (inventory == entry.end() || inventory->is_null()) {
                return;
            }
            if (!inventory->is_array()) {
                throw std::runtime_error("Agent inventory must be an array");
            }
            agent.inventory = readItems(*inventory);
            std::ranges::sort(agent.inventory, {}, &scene::InventoryItem::type);
        }

        void readAgents(scene::MatrixSnapshot &snapshot, const json &data) {
            const auto &agents = data.at("agents");
            if (!agents.is_array()) {
                throw std::runtime_error("GET_MATRIX data.agents must be an array");
            }

            for (const auto &entry: agents) {
                const auto id = readUnsigned(entry.at("agentId"));
                const auto &position = entry.at("position");
                scene::AgentView agent;
                agent.x = readUnsigned(position.at("x"));
                agent.y = readUnsigned(position.at("y"));
                const auto subCell = readUnsigned(entry.at("subCell"));
                if (agent.x >= snapshot.width || agent.y >= snapshot.height ||
                    subCell >= scene::CELL_OFFSETS.size()) {
                    throw std::runtime_error("Agent position outside the matrix");
                }
                agent.position = placeOf(agent.x, agent.y, subCell, 0.05f);
                readStats(agent, entry);
                readActivity(agent, entry);
                readInventory(agent, entry);
                if (!snapshot.agents.emplace(id, std::move(agent)).second) {
                    throw std::runtime_error("Duplicate agent ID in GET_MATRIX");
                }
            }
        }

        void readResources(scene::MatrixSnapshot &snapshot, const json &data) {
            const auto &resources = data.at("resources");
            if (!resources.is_array()) {
                throw std::runtime_error("Resources must be an array");
            }

            for (const auto &entry: resources) {
                const auto &position = entry.at("position");
                const auto x = readUnsigned(position.at("x"));
                const auto y = readUnsigned(position.at("y"));
                const auto subCell = readUnsigned(entry.at("subCell"));
                if (x >= snapshot.width || y >= snapshot.height || subCell >= scene::CELL_OFFSETS.size()) {
                    throw std::runtime_error("Resource outside the matrix");
                }
                snapshot.resources.push_back({
                    .type = entry.at("type").get<int>(),
                    .position = placeOf(x, y, subCell, 0.12f)
                });
            }
        }

        void readBoxes(scene::MatrixSnapshot &snapshot, const json &data) {
            const auto boxes = data.find("boxes");
            if (boxes == data.end()) {
                return;
            }
            if (!boxes->is_array()) {
                throw std::runtime_error("GET_MATRIX data.boxes must be an array");
            }
            for (const auto &entry: *boxes) {
                const auto &position = entry.at("position");
                scene::MysteryBoxView box{
                    .id = readUnsigned(entry.at("id")),
                    .x = readUnsigned(position.at("x")),
                    .y = readUnsigned(position.at("y")),
                    .rarity = readUnsigned(entry.at("rarity"))
                };
                if (box.x >= snapshot.width || box.y >= snapshot.height) {
                    throw std::runtime_error("Mystery box outside the matrix");
                }
                if (const auto opener = entry.find("openedBy"); opener != entry.end() && !opener->is_null()) {
                    box.openedBy = readUnsigned(*opener);
                    box.content = readItems(entry.at("content"));
                }
                snapshot.boxes.push_back(std::move(box));
            }
        }
    }

    scene::MatrixSnapshot parseSnapshot(const json &response) {
        const auto &matrix = response.at("matrix");
        scene::MatrixSnapshot snapshot;
        snapshot.width = readUnsigned(matrix.at("xSize"));
        snapshot.height = readUnsigned(matrix.at("ySize"));
        if (snapshot.width == 0 || snapshot.height == 0 || snapshot.width > 65536 / snapshot.height) {
            throw std::runtime_error("Invalid or too large matrix dimensions");
        }

        const auto &data = matrix.at("data");
        readAgents(snapshot, data);
        readResources(snapshot, data);
        readBoxes(snapshot, data);
        return snapshot;
    }
}
