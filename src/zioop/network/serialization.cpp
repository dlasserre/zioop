#include <nlohmann/json.hpp>

#include "zioop/network/serialization.hpp"

import std;
import zioop.core.snapshots;

namespace network {
    namespace {
        nlohmann::json toJson(const core::Result::Move &move) {
            return {{"position", {{"x", move.position->x},{"y", move.position->y}}}};
        }

        nlohmann::json toJson(const core::Result::Attack &attack) {
            return {
                {"targetId", attack.targetId},
                {"killed", attack.status}
            };
        }

        nlohmann::json toJson(const core::Result::Heal &heal) {
            return {
                {"success", heal.success}
            };
        }

        nlohmann::json toJson(const core::Result::Inventory &inventory) {
            nlohmann::json items = nlohmann::json::array({});
            for (const auto &[type, quantity]: inventory.inventory) {
                items.push_back({
                    {"type", type},
                    {"quantity", quantity}
                });
            }
            return {
                {"resources", items}
            };
        }

        nlohmann::json toJson(const core::Result::Give &give) {
            return {
                {"targetId", give.targetId},
                {"status", give.status},
                {"resource", static_cast<int>(give.resourceType)}
            };
        }

        nlohmann::json toJson(const core::Result::Invocation &invocation) {
            return {
                {"spawnedAgentId", invocation.spawnedAgentId},
                {"position", {invocation.position->x, invocation.position->y}}
            };
        }

        nlohmann::json toJson(const core::Result::Look &look) {
            nlohmann::json payload = {
                {"cells", nlohmann::json::array()},
            };

            for (const auto &[position, resources, agents]: look.cells) {
                const auto &[x, y] = position;
                nlohmann::json cellJson = {
                    {"position", {x, y}},
                    {"resources", nlohmann::json::array()}
                };

                for (const auto &[type]: resources) {
                    cellJson["resources"].push_back({
                        {"type", type}
                    });
                }

                for (const auto &[id, level, health]: agents) {
                    cellJson["agents"].push_back({
                        {"id", id},
                        {"level", level},
                        {"health", health}
                    });
                }

                payload["cells"].push_back(std::move(cellJson));
            }

            return payload;
        }

        nlohmann::json toJson(const core::Result::Broadcast &) {
            return {{}};
        }

        nlohmann::json toJson(const core::Result::Hello &hello) {
            return {{"position", {{"x", hello.position.x},{"y", hello.position.y}}}};
        }

        nlohmann::json toJson(const core::Result::Ritual &ritual) {
            return {{"status", ritual.result}};
        }

        nlohmann::json toJson(const core::Result::Error &error) {
            return {
                {"errorCode", error.errorCode},
                {"message", error.message}
            };
        }

        nlohmann::json toJson(const core::Result::ObservedResource &resource) {
            return {
                {"type", resource.type}
            };
        }

        nlohmann::json toJson(const core::Result::ObservedAgent &resource) {
            return {
                {"id", resource.id},
                {"level", resource.level},
                {"health", resource.health},
            };
        }

        nlohmann::json toJson(const core::Result::Taken &resource) {
            return {
                {"inventory", toJson(core::Result::Inventory{.inventory = resource.inventory})},
                {"taken", resource.taken},
            };
        }

        nlohmann::json toJson(const core::Result::Dropped &dropped) {
            return {
                {"success", dropped.success}
            };
        }

        nlohmann::json toJson(const core::MatrixSnapshot &snapshot) {
            nlohmann::json resources = nlohmann::json::array();
            nlohmann::json agents = nlohmann::json::array();

            for (const auto &resource: snapshot.resources) {
                nlohmann::json resourceJson{
                    {"position", {{"x", resource.position.x}, {"y", resource.position.y}}}
                };
                resourceJson["type"] = resource.type;
                resourceJson["subCell"] = resource.subCell;
                resources.push_back(std::move(resourceJson));
            }

            for (const auto &agent: snapshot.agents) {
                nlohmann::json agentJson{
                    {"position", {{"x", agent.position.x}, {"y", agent.position.y}}}
                };
                agentJson["agentId"] = agent.agentId;
                agentJson["teamId"] = agent.teamId;
                agentJson["subCell"] = agent.subCell;
                agentJson["health"] = agent.health;
                agentJson["level"] = agent.level;
                agentJson["ritual"] = agent.ritual;
                agentJson["model"] = agent.model;

                if (agent.lookDirection) {
                    agentJson["look"] = {
                        {"direction", static_cast<std::uint16_t>(*agent.lookDirection)},
                        {"count", agent.lookCount}
                    };
                }

                if (agent.attackTarget) {
                    agentJson["attack"] = {
                        {"targetId", *agent.attackTarget},
                        {"count", agent.attackCount}
                    };
                }

                if (agent.message) {
                    agentJson["message"] = *agent.message;
                }

                auto &inventoryJson = agentJson["inventory"] = nlohmann::json::array();
                for (const auto &[type, quantity]: agent.inventory) {
                    inventoryJson.push_back({
                        {"type", type},
                        {"quantity", quantity}
                    });
                }

                agents.push_back(std::move(agentJson));
            }

            return {
                {
                    "matrix", {
                        {"xSize", snapshot.sizeX},
                        {"ySize", snapshot.sizeY},
                        {
                            "data", {
                                {"resources", std::move(resources)},
                                {"agents", std::move(agents)},
                            }
                        }
                    }
                }
            };
        }

        nlohmann::json toJson(const core::Event::Message &message) {
            return {
                {"type", "Message"},
                {"speakerId", message.speakerId},
                {"message", message.message},
                {"direction", message.direction}
            };
        }

        nlohmann::json toJson(const core::Event::Died &) {
            return {{"type", "Died"}};
        }

        nlohmann::json toJson(const core::Event::Disconnected &) {
            return {{"type", "Disconnected"}};
        }

        nlohmann::json toJson(const core::Event::RitualCompleted &ritual) {
            return {
                {"type", "Ritual"},
                {"level", ritual.level}
            };
        }

        nlohmann::json toJson(const core::Event::DeletedRottenResources &event) {
            nlohmann::json result{
                {"type", "RottenResources"},
                {"resources", nlohmann::json::array()}
            };
            for (const auto &r: event.resources) {
                result["resources"].push_back(r);
            }
            return result;
        }
    }

    template<typename T>
    nlohmann::json serializeVariant(const T &result) {
        nlohmann::json payload = std::visit(
            [](const auto &data) { return toJson(data); },
            result.data
        );
        payload["agentId"] = result.agentId;
        return payload;
    }

    nlohmann::json serialize(const core::Result &resource) {
        return serializeVariant(resource);
    }

    nlohmann::json serialize(const core::Event &event) {
        return serializeVariant(event);
    }

    nlohmann::json serialize(const core::MatrixSnapshot &snapshot) {
        return toJson(snapshot);
    }
}
