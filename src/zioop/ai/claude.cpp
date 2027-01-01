#include <nlohmann/json.hpp>
#include "zioop/ai/claude.hpp"


import std;
import zioop.core.results;


namespace ai {

namespace {
    constexpr std::uint64_t MemoryLifetime = 80;
    constexpr std::uint64_t ShoutCooldown = 25;
    constexpr int ExplorationRadius = 6;
    constexpr std::size_t MaxTeamSize = 4;
    constexpr std::uint64_t InvocationWarmup = 5;
    constexpr std::uint64_t InvocationCooldown = 30;
    constexpr std::uint64_t InvocationBackoff = 60;
    constexpr int Damage = 2;
    constexpr int LowHealth = 30;
    constexpr int BaseHealth = 100;
    constexpr int HealthPerLevel = 25;
    constexpr int HealPercent = 40;
    constexpr int HurtHealPercent = 60;
    constexpr int HealPoints = 50;
    constexpr std::size_t Water = 3;
    constexpr std::size_t HealReserve = 2;
    constexpr std::uint64_t HealBackoff = 10;
    constexpr std::uint64_t FleeDuration = 4;
    constexpr std::uint64_t SpareAfterFlight = 40;
    constexpr std::uint64_t GiveBackoff = 10;
    constexpr std::uint64_t RequestCooldown = 30;
    constexpr std::uint64_t RequestLifetime = 40;
    constexpr int RallyDistance = 4;

    // Copies des règles du serveur : requirementsAgentInvocation et World::attackRefusal.
    // LevelProtects : true si un agent ne peut pas frapper un niveau supérieur au sien.
    constexpr std::array<std::size_t, 4> InvocationCost{16, 8, 4, 0};
    constexpr bool LevelProtects = false;

    constexpr std::array<std::string_view, 4> RequestNames{"pomme", "gateau", "viande", "eau"};

    constexpr std::array<int, 4> ShelfLife{30, 15, 12, (std::numeric_limits<int>::max)()};

    constexpr std::array<const char *, 4> ResourceNames{"une pomme", "un gâteau", "de la viande", "de l'eau magique"};

    std::mt19937 &rng() {
        static thread_local std::mt19937 generator{std::random_device{}()};
        return generator;
    }

    std::optional<Claude::Point> readPoint(const nlohmann::json &value) {
        if (value.is_array() && value.size() == 2 && value[0].is_number_integer() && value[1].is_number_integer()) {
            return Claude::Point{value[0].get<int>(), value[1].get<int>()};
        }
        if (value.is_object() && value.contains("x") && value.contains("y") &&
            value["x"].is_number_integer() && value["y"].is_number_integer()) {
            return Claude::Point{value["x"].get<int>(), value["y"].get<int>()};
        }
        return std::nullopt;
    }

    std::optional<core::Direction> directionOf(const nlohmann::json &parameters) {
        const auto field = parameters.find("direction");
        if (field == parameters.end() || !field->is_number_unsigned()) {
            return std::nullopt;
        }
        return static_cast<core::Direction>(field->get<std::uint16_t>());
    }

    Claude::Point step(const Claude::Point &from, const core::Direction direction) {
        switch (direction) {
            case core::Direction::NORTH: return {from.first, from.second - 1};
            case core::Direction::SOUTH: return {from.first, from.second + 1};
            case core::Direction::EAST: return {from.first + 1, from.second};
            case core::Direction::WEST: return {from.first - 1, from.second};
        }
        return from;
    }

    int distance(const Claude::Point &a, const Claude::Point &b) {
        return std::abs(a.first - b.first) + std::abs(a.second - b.second);
    }

    std::string describe(const Claude::Point &point) {
        return std::format("({}, {})", point.first, point.second);
    }
}

Claude::Counts Claude::requirements(const Memory &memory) const {
    switch (memory.level) {
        case 1: return {8, 4, 2, 1};
        case 2: return {14, 6, 4, 2};
        case 3: return {22, 9, 6, 3};
        default: return {};
    }
}

std::size_t Claude::livingAgents() const {
    return static_cast<std::size_t>(std::ranges::count_if(m_memory | std::views::keys,
                                                          [this](const std::size_t id) { return !isDead(id); }));
}

// Un renfort par niveau : l'équipe vise un agent de plus que le plus haut niveau atteint, jusqu'à MaxTeamSize.
bool Claude::teamIncomplete() const {
    int highest = 1;
    for (const auto &[id, ally]: m_memory) {
        if (!isDead(id)) {
            highest = (std::max)(highest, ally.level);
        }
    }
    const auto target = (std::min)(MaxTeamSize, static_cast<std::size_t>(highest) + 1);
    return livingAgents() + m_pendingInvocations < target;
}

// Ce que l'agent cherche à réunir : le prochain rituel et, tant que l'équipe n'est pas au complet, un renfort.
Claude::Counts Claude::needs(const Memory &memory) const {
    auto needed = requirements(memory);
    if (teamIncomplete()) {
        for (std::size_t type = 0; type < ResourceKinds; ++type) {
            needed[type] = (std::max)(needed[type], InvocationCost[type]);
        }
    }
    return needed;
}

bool Claude::canPerformRitual(const Memory &memory) const {
    const auto needed = requirements(memory);
    if (memory.ritualBackoff > 0 || std::ranges::all_of(needed, [](const std::size_t value) { return value == 0; })) {
        return false;
    }
    return std::ranges::all_of(std::views::iota(0uz, ResourceKinds), [&](const std::size_t type) {
        return memory.inventory[type] >= needed[type];
    });
}

std::optional<int> Claude::wantedResourceAt(const Memory &memory, const Point &point) const {
    const auto cell = memory.cells.find(point);
    if (cell == memory.cells.end()) {
        return std::nullopt;
    }

    const auto goal = needs(memory);
    const bool collectAnything = memory.ritualBackoff > 0 ||
                                 std::ranges::all_of(goal, [](const std::size_t value) { return value == 0; });

    auto needed = goal;
    needed[Water] = (std::max)(needed[Water], HealReserve);

    const auto deficitOf = [&](const std::size_t type) {
        return needed[type] > memory.inventory[type] ? needed[type] - memory.inventory[type] : std::size_t{0};
    };

    const auto longerLivedDeficit = [&](const std::size_t type) {
        std::size_t missing = 0;
        for (std::size_t other = 0; other < ResourceKinds; ++other) {
            if (!memory.untakeable[other] && ShelfLife[other] > ShelfLife[type] &&
                goal[other] > memory.inventory[other]) {
                missing += goal[other] - memory.inventory[other];
            }
        }
        return missing;
    };

    std::optional<int> best;
    std::size_t bestDeficit = 0;
    for (std::size_t type = 0; type < ResourceKinds; ++type) {
        if (cell->second.resources[type] == 0 || memory.untakeable[type]) {
            continue;
        }
        const std::size_t deficit = deficitOf(type);
        if (deficit > 0 && longerLivedDeficit(type) > deficit) {
            continue;
        }
        if ((deficit > bestDeficit) || (collectAnything && !best)) {
            best = static_cast<int>(type);
            bestDeficit = deficit;
        }
    }
    return best;
}

void Claude::absorbLook(Memory &memory, const nlohmann::json &payload) {
    const auto cells = payload.find("cells");
    if (cells == payload.end() || !cells->is_array()) {
        return;
    }

    Point richest{};
    std::size_t richestCount = 0;

    for (const auto &cell: *cells) {
        if (!cell.is_object()) {
            continue;
        }
        const auto position = readPoint(cell.value("position", nlohmann::json{}));
        if (!position) {
            continue;
        }

        KnownCell known{.seenAt = memory.clock};
        if (const auto resources = cell.find("resources"); resources != cell.end() && resources->is_array()) {
            for (const auto &resource: *resources) {
                const int type = resource.is_object() ? resource.value("type", -1) : -1;
                if (type >= 0 && type < static_cast<int>(ResourceKinds)) {
                    ++known.resources[static_cast<std::size_t>(type)];
                }
            }
        }
        memory.cells[*position] = known;

        std::erase_if(memory.enemies, [&](const auto &entry) {
            return entry.second.position == *position && entry.second.seenAt < memory.clock;
        });
        if (const auto agents = cell.find("agents"); agents != cell.end() && agents->is_array()) {
            for (const auto &other: *agents) {
                if (!other.is_object() || !other.contains("id") || !other["id"].is_number_unsigned()) {
                    continue;
                }
                const auto id = other["id"].get<std::size_t>();
                const int health = other.value("health", 100);
                if (isOwnAgent(id)) {
                    if (const auto ally = m_memory.find(id); ally != m_memory.end()) {
                        feelHealth(ally->second, health);
                    }
                    continue;
                }
                const int level = other.value("level", 1);
                memory.enemies[id] = {.position = *position, .level = level, .health = health, .seenAt = memory.clock};
                if (level > memory.level && memory.clock - memory.lastShout > ShoutCooldown) {
                    memory.pendingShout = std::format("Attention, ennemi niveau {} en {},{}", level,
                                                      position->first, position->second);
                }
            }
        }

        memory.maxX = memory.maxX.transform([&](const int x) { return (std::max)(x, position->first); });
        memory.maxY = memory.maxY.transform([&](const int y) { return (std::max)(y, position->second); });

        const auto total = std::ranges::fold_left(known.resources, std::size_t{0}, std::plus{});
        if (memory.position && *position != *memory.position && total > richestCount) {
            richest = *position;
            richestCount = total;
        }
    }

    if (richestCount >= 2 && memory.clock - memory.lastShout > ShoutCooldown) {
        memory.pendingShout = std::format("Ressources en {},{}", richest.first, richest.second);
    }
}

bool Claude::absorbRitualEvent(Memory &memory, const nlohmann::json &payload) {
    if (!payload.is_object() || payload.value("type", std::string{}) != "Ritual") {
        return false;
    }
    memory.inRitual = false;
    memory.ritualLooks = 0;
    memory.needInventory = true;
    if (payload.contains("level") && payload["level"].is_number_integer()) {
        memory.level = payload["level"].get<int>();
        memory.pendingShout = std::format("Niveau {} atteint !", memory.level);
    }
    memory.health = maxHealth(memory.level);
    return true;
}

void Claude::absorbRotten(Memory &memory, const std::vector<int> &lost) {
    for (const int type: lost) {
        if (type >= 0 && type < static_cast<int>(ResourceKinds)) {
            auto &count = memory.inventory[static_cast<std::size_t>(type)];
            count = count > 0 ? count - 1 : 0;
        }
    }
}

void Claude::absorbRumors(const std::size_t agentId, Memory &memory) {
    static const std::regex coordinates(R"((\d+)\s*,\s*(\d+))");
    static const std::regex request(R"(Besoin de (\w+) x(\d+) en (\d+)\s*,\s*(\d+))");

    std::erase_if(memory.requests, [&memory](const auto &entry) {
        return memory.clock > entry.second.heardAt + RequestLifetime;
    });

    const auto heard = takeHeard(agentId);
    if (!heard) {
        return;
    }

    std::smatch match;
    if (std::regex_search(heard->message, match, request)) {
        const auto kind = std::ranges::find(RequestNames, match[1].str());
        if (kind != RequestNames.end() && heard->speakerId && *heard->speakerId != agentId &&
            isOwnAgent(*heard->speakerId)) {
            const Point where{std::stoi(match[3].str()), std::stoi(match[4].str())};
            memory.requests[*heard->speakerId] = {
                .type = static_cast<std::size_t>(kind - RequestNames.begin()),
                .where = where,
                .heardAt = memory.clock
            };
            std::println("[{}] L'allie #{} demande {} en {}", agentId, *heard->speakerId, *kind, describe(where));
        }
        return;
    }

    if (heard->message.find("ennemi") != std::string::npos || !std::regex_search(heard->message, match, coordinates)) {
        return;
    }

    const Point point{std::stoi(match[1].str()), std::stoi(match[2].str())};
    auto &cell = memory.cells[point];
    if (memory.clock - cell.seenAt > 5 || std::ranges::all_of(cell.resources, [](const std::size_t value) { return value == 0; })) {
        cell.resources.fill(1);
        cell.seenAt = memory.clock;
    }
    std::println("[{}] Rumeur entendue : ressources en {}", agentId, describe(point));
}

void Claude::remember(Memory &memory, const Decision &previous, const bool ok, const nlohmann::json &payload) {
    using MessageType = network::Protocol::MessageType;

    switch (previous.command) {
        case MessageType::MOVE: {
            if (ok) {
                if (const auto position = readPoint(payload.value("position", nlohmann::json{}))) {
                    memory.position = position;
                }
                break;
            }
            const auto direction = directionOf(previous.parameters);
            if (memory.position && direction) {
                const bool outOfMap = payload.value("message", std::string{}) == "Cell out of matrix";
                if (outOfMap && *direction == core::Direction::EAST) {
                    memory.maxX = memory.position->first;
                } else if (outOfMap && *direction == core::Direction::SOUTH) {
                    memory.maxY = memory.position->second;
                }
                auto &blocked = memory.cells[step(*memory.position, *direction)];
                blocked.resources.fill(0);
                blocked.seenAt = memory.clock + MemoryLifetime;
            }
            memory.target.reset();
            break;
        }
        case MessageType::LOOK:
            if (ok) {
                absorbLook(memory, payload);
            }
            break;
        case MessageType::TAKE:
        case MessageType::INVENTORY: {
            const auto type = previous.parameters.value("type", -1);
            if (previous.command == MessageType::TAKE && memory.position) {
                auto &here = memory.cells[*memory.position];
                if (type >= 0 && type < static_cast<int>(ResourceKinds)) {
                    auto &count = here.resources[static_cast<std::size_t>(type)];
                    count = ok && count > 0 ? count - 1 : 0;
                }
            }
            if (!ok) {
                if (previous.command == MessageType::TAKE && type >= 0 && type < static_cast<int>(ResourceKinds) &&
                    payload.value("message", std::string{}) == "Type not found") {
                    memory.untakeable[static_cast<std::size_t>(type)] = true;
                    std::println("[{}] Type {} refuse par le serveur, je l'ignore desormais.",
                                 previous.parameters.value("agentID", 0), type);
                }
                break;
            }
            const auto &holder = previous.command == MessageType::TAKE && payload.contains("inventory")
                                     ? payload.at("inventory")
                                     : payload;
            if (const auto items = holder.find("resources"); items != holder.end() && items->is_array()) {
                Counts inventory{};
                for (const auto &item: *items) {
                    if (!item.is_object()) {
                        continue;
                    }
                    const int itemType = item.value("type", -1);
                    if (itemType >= 0 && itemType < static_cast<int>(ResourceKinds)) {
                        inventory[static_cast<std::size_t>(itemType)] = item.value("quantity", std::size_t{0});
                    }
                }
                memory.inventory = inventory;
            }
            if (const auto health = payload.find("health"); health != payload.end() && health->is_number_integer()) {
                feelHealth(memory, health->get<int>());
            }
            if (memory.ritualBackoff > 0 && previous.command == MessageType::TAKE && ok) {
                --memory.ritualBackoff;
            }
            break;
        }
        case MessageType::ATTACK:
            rememberAttack(memory, previous, ok, payload);
            break;
        case MessageType::GIVE:
            rememberGive(memory, previous, ok, payload);
            break;
        case MessageType::INVOCATION:
            rememberInvocation(memory, previous, ok, payload);
            break;
        case MessageType::HEAL:
            rememberHeal(memory, previous, ok, payload);
            break;
        case MessageType::RITUAL:
            if (!ok) {
                memory.ritualBackoff = 6;
                break;
            }
            if (!absorbRitualEvent(memory, payload)) {
                memory.inRitual = true;
                memory.ritualLooks = 0;
                memory.plannedMove.reset();
                memory.target.reset();
            }
            break;
        default:
            break;
    }
}

std::optional<Claude::Point> Claude::chooseTarget(Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }
    const Point here = *memory.position;

    std::optional<Point> best;
    float bestScore = 0.0f;
    for (const auto &[point, cell]: memory.cells) {
        if (point == here || memory.clock > cell.seenAt + MemoryLifetime) {
            continue;
        }
        if (!wantedResourceAt(memory, point)) {
            continue;
        }
        const auto total = std::ranges::fold_left(cell.resources, std::size_t{0}, std::plus{});
        const float score = static_cast<float>(total) / static_cast<float>(distance(here, point) + 1);
        if (score > bestScore) {
            bestScore = score;
            best = point;
        }
    }
    if (best) {
        return best;
    }

    std::uniform_real_distribution<float> jitter(0.0f, 0.3f);
    for (int dy = -ExplorationRadius; dy <= ExplorationRadius; ++dy) {
        for (int dx = -ExplorationRadius; dx <= ExplorationRadius; ++dx) {
            const Point point{here.first + dx, here.second + dy};
            const int away = distance(here, point);
            if (away == 0 || away > ExplorationRadius || point.first < 0 || point.second < 0 ||
                (memory.maxX && point.first > *memory.maxX) || (memory.maxY && point.second > *memory.maxY)) {
                continue;
            }
            const auto cell = memory.cells.find(point);
            const float staleness = cell == memory.cells.end()
                                        ? 150.0f
                                        : static_cast<float>(memory.clock > cell->second.seenAt ? memory.clock - cell->second.seenAt : 0);
            const float score = staleness / static_cast<float>(away + 2) + jitter(rng());
            if (score > bestScore) {
                bestScore = score;
                best = point;
            }
        }
    }
    return best;
}

void Claude::rememberAttack(Memory &memory, const Decision &previous, const bool ok, const nlohmann::json &payload) {
    const auto target = previous.parameters.value("targetId", std::size_t{0});
    const auto self = previous.parameters.value("agentID", std::size_t{0});

    // Le champ "killed" porte un AttackStatus numérique, et un refus arrive aussi en réponse OK.
    using Status = core::Result::AttackStatus;
    const auto status = static_cast<Status>(payload.value("killed", -1));

    if (ok && (status == Status::KILLED || status == Status::DAMAGED)) {
        if (status == Status::KILLED) {
            memory.enemies.erase(target);
            memory.pendingShout = std::format("Ennemi #{} vaincu !", target);
            std::println("[{}] Ennemi #{} vaincu.", self, target);
        } else {
            if (const auto enemy = memory.enemies.find(target); enemy != memory.enemies.end()) {
                enemy->second.health -= memory.level * Damage;
            }
            std::println("[{}] Touche l'ennemi #{}.", self, target);
        }
        return;
    }

    const auto reason = ok
        ? std::string{core::Result::attackStatusErrorMessage(status)}
        : payload.value("message", std::string{});
    if (reason.find("too strong") != std::string::npos) {
        memory.spared[target] = memory.clock + 60;
        if (const auto enemy = memory.enemies.find(target); enemy != memory.enemies.end()) {
            enemy->second.level = (std::max)(enemy->second.level, memory.level + 1);
        }
    } else if (reason.find("yourself") != std::string::npos) {
        memory.spared[target] = (std::numeric_limits<std::uint64_t>::max)();
        memory.enemies.erase(target);
    } else if (reason.find("Ritual") == std::string::npos) {
        memory.enemies.erase(target);
    }
}

bool Claude::wantsReinforcement(const Memory &memory) const {
    return memory.clock > InvocationWarmup &&
           memory.clock >= memory.nextInvocation &&
           std::ranges::all_of(std::views::iota(0uz, ResourceKinds), [&](const std::size_t type) {
               return memory.inventory[type] >= InvocationCost[type];
           }) &&
           teamIncomplete();
}

Claude::Counts Claude::deficit(const Memory &memory) const {
    const auto needed = needs(memory);
    Counts missing{};
    for (std::size_t type = 0; type < ResourceKinds; ++type) {
        missing[type] = needed[type] > memory.inventory[type] ? needed[type] - memory.inventory[type] : 0;
    }
    return missing;
}

Claude::Counts Claude::surplus(const Memory &memory) const {
    const auto needed = needs(memory);
    Counts extra{};
    for (std::size_t type = 0; type < ResourceKinds; ++type) {
        extra[type] = memory.inventory[type] > needed[type] ? memory.inventory[type] - needed[type] : 0;
    }
    return extra;
}

std::optional<std::pair<std::size_t, int>> Claude::donation(const std::size_t agentId, const Memory &memory) const {
    if (!memory.position || memory.clock < memory.nextGive) {
        return std::nullopt;
    }

    const auto extra = surplus(memory);
    std::optional<std::pair<std::size_t, int>> best;
    std::size_t bestNeed = 0;
    for (const auto &[allyId, ally]: m_memory) {
        if (allyId == agentId || ally.inRitual || ally.position != memory.position) {
            continue;
        }
        const auto missing = deficit(ally);
        for (const auto [type, spare]: std::views::enumerate(extra)) {
            if (spare > 0 && missing[type] > bestNeed) {
                best = std::pair{allyId, static_cast<int>(type)};
                bestNeed = missing[type];
            }
        }
    }
    return best;
}

std::optional<Claude::Point> Claude::allyInNeed(const std::size_t agentId, const Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }

    const auto extra = surplus(memory);
    std::optional<Point> closest;
    int closestDistance = (std::numeric_limits<int>::max)();
    for (const auto &[allyId, request]: memory.requests) {
        if (allyId == agentId || request.type >= ResourceKinds || extra[request.type] == 0) {
            continue;
        }
        Point where = request.where;
        if (const auto ally = m_memory.find(allyId); ally != m_memory.end()) {
            if (ally->second.inRitual || deficit(ally->second)[request.type] == 0) {
                continue;
            }
            if (ally->second.position) {
                where = *ally->second.position;
            }
        }
        const int away = distance(*memory.position, where);
        if (away < closestDistance) {
            closest = where;
            closestDistance = away;
        }
    }
    return closest;
}

std::optional<std::string> Claude::resourceRequest(const Memory &memory) const {
    if (!memory.position || m_memory.size() < 2 || memory.clock < memory.lastRequest + RequestCooldown) {
        return std::nullopt;
    }

    const auto missing = deficit(memory);
    std::size_t worst = 0;
    for (std::size_t type = 1; type < ResourceKinds; ++type) {
        if (missing[type] > missing[worst]) {
            worst = type;
        }
    }
    if (missing[worst] == 0) {
        return std::nullopt;
    }

    return std::format("Besoin de {} x{} en {},{}", RequestNames[worst], missing[worst],
                       memory.position->first, memory.position->second);
}

void Claude::rememberGive(Memory &memory, const Decision &previous, const bool ok, const nlohmann::json &payload) {
    const auto self = previous.parameters.value("agentID", std::size_t{0});
    const auto targetId = previous.parameters.value("target", std::size_t{0});
    const int type = previous.parameters.value("type", -1);

    // Un don refusé arrive aussi en réponse OK, avec un GiveStatus différent de GIVEN.
    if (!ok || payload.value("status", -1) != std::to_underlying(core::Result::GiveStatus::GIVEN)) {
        memory.nextGive = memory.clock + GiveBackoff;
        std::println(std::cerr, "[{}] Don refuse : {}", self, payload.value("message", std::string{}));
        return;
    }

    if (type < 0 || type >= static_cast<int>(ResourceKinds)) {
        return;
    }

    auto &mine = memory.inventory[static_cast<std::size_t>(type)];
    mine = mine > 0 ? mine - 1 : 0;
    if (const auto ally = m_memory.find(targetId); ally != m_memory.end()) {
        ++ally->second.inventory[static_cast<std::size_t>(type)];
        if (deficit(ally->second)[static_cast<std::size_t>(type)] == 0) {
            memory.requests.erase(targetId);
        }
    }
    std::println("[{}] J'ai donne {} a l'allie #{}.", self, ResourceNames[static_cast<std::size_t>(type)], targetId);
}

void Claude::rememberInvocation(Memory &memory, const Decision &previous, const bool ok, const nlohmann::json &payload) {
    const auto self = previous.parameters.value("agentID", std::size_t{0});

    if (m_pendingInvocations > 0) {
        --m_pendingInvocations;
    }

    if (!ok) {
        memory.nextInvocation = memory.clock + InvocationBackoff;
        memory.needInventory = true;
        std::println(std::cerr, "[{}] Invocation refusee : {}", self, payload.value("message", std::string{}));
        return;
    }

    for (std::size_t type = 0; type < ResourceKinds; ++type) {
        memory.inventory[type] -= (std::min)(memory.inventory[type], InvocationCost[type]);
    }

    memory.nextInvocation = memory.clock + InvocationCooldown;
    const auto spawned = payload.value("spawnedAgentId", std::size_t{0});
    if (spawned != 0) {
        memory.pendingShout = std::format("Renfort #{} invoque", spawned);
    }
}

// Un adversaire plus fort ne s'attaque qu'à plusieurs : la règle du serveur doit le permettre et le niveau de
// l'agent, ajouté à ceux des alliés sur la case, atteindre le sien.
bool Claude::canStrike(const Memory &memory, const Enemy &enemy) const {
    if (enemy.level <= memory.level) {
        return true;
    }
    if (LevelProtects) {
        return false;
    }

    int group = memory.level;
    for (const auto &[id, ally]: m_memory) {
        if (&ally != &memory && ally.position == enemy.position && !isDead(id)) {
            group += ally.level;
        }
    }
    return group >= enemy.level;
}

std::optional<std::size_t> Claude::enemyToStrike(const Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }

    // La plus blessée d'abord, pour que l'équipe frappe la même cible.
    std::optional<std::size_t> best;
    int bestHealth = (std::numeric_limits<int>::max)();
    for (const auto &[id, enemy]: memory.enemies) {
        if (enemy.position != *memory.position || memory.clock > enemy.seenAt + 2 || !canStrike(memory, enemy)) {
            continue;
        }
        if (const auto spared = memory.spared.find(id); spared != memory.spared.end() && spared->second > memory.clock) {
            continue;
        }
        if (enemy.health < bestHealth) {
            best = id;
            bestHealth = enemy.health;
        }
    }
    return best;
}

// Un allié proche qui partage sa case avec un ennemi : le rejoindre pour frapper à plusieurs.
std::optional<Claude::Point> Claude::allyFighting(const Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }

    std::optional<Point> closest;
    int closestDistance = RallyDistance + 1;
    for (const auto &[id, ally]: m_memory) {
        if (&ally == &memory || !ally.position || isDead(id)) {
            continue;
        }
        const bool engaged = std::ranges::any_of(ally.enemies | std::views::values, [&ally](const Enemy &enemy) {
            return enemy.position == *ally.position && ally.clock <= enemy.seenAt + 2;
        });
        const int away = distance(*memory.position, *ally.position);
        if (engaged && away > 0 && away < closestDistance) {
            closest = ally.position;
            closestDistance = away;
        }
    }
    return closest;
}

void Claude::feelHealth(Memory &memory, const int health) {
    if (health < memory.health) {
        memory.hurtAt = memory.clock;
    }
    memory.health = health;
}

int Claude::maxHealth(const int level) {
    return BaseHealth + ((std::max)(level, 1) - 1) * HealthPerLevel;
}

bool Claude::wantsHeal(const Memory &memory) const {
    if (memory.inventory[Water] == 0 || memory.clock < memory.nextHeal) {
        return false;
    }
    const int full = maxHealth(memory.level);
    if (memory.health >= full) {
        return false;
    }
    const bool critical = memory.health * 100 <= full * HealPercent;
    const bool underFire = memory.clock <= memory.hurtAt + 2 && memory.health * 100 <= full * HurtHealPercent;
    return critical || underFire;
}

void Claude::rememberHeal(Memory &memory, const Decision &previous, const bool ok, const nlohmann::json &payload) {
    const auto self = previous.parameters.value("agentID", std::size_t{0});

    if (!ok || !payload.value("success", false)) {
        memory.nextHeal = memory.clock + HealBackoff;
        memory.needInventory = true;
        std::println(std::cerr, "[{}] Soin refuse : {}", self, payload.value("message", std::string{"pas d'eau magique"}));
        return;
    }

    auto &water = memory.inventory[Water];
    water = water > 0 ? water - 1 : 0;
    const auto health = payload.find("health");
    memory.health = health != payload.end() && health->is_number_integer()
                        ? health->get<int>()
                        : (std::min)(maxHealth(memory.level), memory.health + HealPoints);
    memory.hurtAt = 0;
    std::println("[{}] Soigne avec de l'eau magique, {} PV.", self, memory.health);
}

std::optional<Claude::Point> Claude::losingFight(const Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }

    int incoming = 0;
    int enemyHealth = 0;
    int weakest = (std::numeric_limits<int>::max)();
    std::optional<Point> closest;
    int closestDistance = (std::numeric_limits<int>::max)();
    for (const auto &enemy: memory.enemies | std::views::values) {
        const int away = distance(*memory.position, enemy.position);
        if (away > 1 || memory.clock > enemy.seenAt + 3) {
            continue;
        }
        if (!LevelProtects || enemy.level >= memory.level) {
            incoming += enemy.level * Damage;
        }
        enemyHealth += (std::max)(enemy.health, 1);
        weakest = (std::min)(weakest, enemy.level);
        if (away < closestDistance) {
            closest = enemy.position;
            closestDistance = away;
        }
    }
    if (!closest || incoming == 0) {
        return std::nullopt;
    }

    int outgoing = 0;
    for (const auto &[id, ally]: m_memory) {
        if (ally.position && (!LevelProtects || ally.level >= weakest) &&
            distance(*ally.position, *memory.position) <= 1 && !isDead(id)) {
            outgoing += ally.level * Damage;
        }
    }

    const int turnsToDie = ((std::max)(memory.health, 1) + incoming - 1) / incoming;
    const int turnsToWin = outgoing == 0
                               ? (std::numeric_limits<int>::max)()
                               : (enemyHealth + outgoing - 1) / outgoing;
    const bool bleeding = memory.clock <= memory.hurtAt + 2 && memory.health <= LowHealth;

    if (turnsToWin > turnsToDie + 1 || bleeding) {
        return closest;
    }
    return std::nullopt;
}

std::optional<std::pair<std::size_t, Claude::Point>> Claude::nearestPrey(const Memory &memory) const {
    if (!memory.position) {
        return std::nullopt;
    }

    std::optional<std::pair<std::size_t, Point>> closest;
    int closestDistance = 5;
    for (const auto &[id, enemy]: memory.enemies) {
        if (!canStrike(memory, enemy) || memory.clock > enemy.seenAt + 10) {
            continue;
        }
        if (const auto spared = memory.spared.find(id); spared != memory.spared.end() && spared->second > memory.clock) {
            continue;
        }
        const int away = distance(*memory.position, enemy.position);
        if (away > 0 && away < closestDistance) {
            closest = std::make_pair(id, enemy.position);
            closestDistance = away;
        }
    }
    return closest;
}

std::optional<core::Direction> Claude::stepAway(const Memory &memory, const Point &danger) const {
    if (!memory.position) {
        return std::nullopt;
    }

    std::optional<core::Direction> best;
    int bestDistance = -1;
    for (const auto direction: directions) {
        const Point next = step(*memory.position, direction);
        if (next.first < 0 || next.second < 0 ||
            (memory.maxX && next.first > *memory.maxX) || (memory.maxY && next.second > *memory.maxY)) {
            continue;
        }
        const int away = distance(next, danger);
        if (away > bestDistance) {
            best = direction;
            bestDistance = away;
        }
    }
    return best;
}

std::optional<core::Direction> Claude::stepToward(const Memory &memory, const Point &target) const {
    if (!memory.position) {
        return std::nullopt;
    }
    const int dx = target.first - memory.position->first;
    const int dy = target.second - memory.position->second;

    const auto horizontal = dx > 0 ? core::Direction::EAST : core::Direction::WEST;
    const auto vertical = dy > 0 ? core::Direction::SOUTH : core::Direction::NORTH;

    if (dx == 0 && dy == 0) {
        return std::nullopt;
    }
    if (dx == 0) {
        return vertical;
    }
    if (dy == 0) {
        return horizontal;
    }
    return std::abs(dx) >= std::abs(dy) ? horizontal : vertical;
}

void Claude::decide(
    const std::size_t agentId,
    Memory &memory,
    const std::optional<network::Protocol::MessageType> previous
) {
    using MessageType = network::Protocol::MessageType;

    absorbRumors(agentId, memory);

    if (memory.inRitual) {
        memory.plannedMove.reset();
        if (memory.ritualLooks < directions.size()) {
            look(agentId, directions[memory.ritualLooks++]);
            return;
        }
        waitForRitual(agentId);
        return;
    }

    if (memory.needInventory) {
        memory.needInventory = false;
        inventory(agentId);
        return;
    }

    if (wantsHeal(memory)) {
        std::println("[{}] Blesse ({}/{} PV), je bois de l'eau magique.", agentId, memory.health, maxHealth(memory.level));
        heal(agentId);
        return;
    }

    if (const auto danger = losingFight(memory)) {
        if (memory.clock >= memory.fleeUntil) {
            std::println("[{}] Combat perdu d'avance ({} PV), je fuis {}.", agentId, memory.health, describe(*danger));
        }
        memory.fleeUntil = memory.clock + FleeDuration;
        memory.fleeFrom = *danger;
        for (const auto &[id, enemy]: memory.enemies) {
            if (distance(enemy.position, *memory.position) <= 1) {
                memory.spared[id] = memory.clock + SpareAfterFlight;
            }
        }
    }

    if (memory.fleeFrom && memory.clock < memory.fleeUntil) {
        if (const auto escape = stepAway(memory, *memory.fleeFrom)) {
            memory.target.reset();
            memory.plannedMove.reset();
            move(agentId, *escape);
            return;
        }
    }
    memory.fleeFrom.reset();

    if (memory.pendingShout) {
        broadcast(agentId, *memory.pendingShout);
        memory.pendingShout.reset();
        memory.lastShout = memory.clock;
        return;
    }

    if (const auto request = resourceRequest(memory)) {
        memory.lastRequest = memory.clock;
        broadcast(agentId, *request);
        return;
    }

    if (const auto target = enemyToStrike(memory)) {
        memory.plannedMove.reset();
        attack(agentId, *target);
        return;
    }

    if (wantsReinforcement(memory)) {
        ++m_pendingInvocations;
        std::println("[{}] J'invoque un renfort (equipe {}/{}).", agentId, livingAgents(), MaxTeamSize);
        invocation(agentId);
        return;
    }

    if (canPerformRitual(memory)) {
        std::println("[{}] J'ai tout ce qu'il faut, je lance le rituel.", agentId);
        ritual(agentId);
        return;
    }

    if (const auto gift = donation(agentId, memory)) {
        give(agentId, gift->first, gift->second);
        return;
    }

    if (memory.position) {
        if (const auto type = wantedResourceAt(memory, *memory.position)) {
            std::println("[{}] Je ramasse {} en {}", agentId, ResourceNames[static_cast<std::size_t>(*type)],
                         describe(*memory.position));
            take(agentId, *type);
            return;
        }
    }

    if (previous == MessageType::LOOK && memory.plannedMove) {
        const auto direction = *memory.plannedMove;
        memory.plannedMove.reset();
        move(agentId, direction);
        return;
    }
    memory.plannedMove.reset();

    if (memory.target && memory.position && *memory.target == *memory.position) {
        memory.target.reset();
    }
    const auto wantedAt = [&](const Point &point) { return wantedResourceAt(memory, point); };
    const bool chasingResources = memory.target.and_then(wantedAt).has_value();
    if (const auto ally = allyInNeed(agentId, memory); ally && !chasingResources) {
        if (memory.target != ally) {
            std::println("[{}] Je rejoins un allie en {} qui a demande des ressources.", agentId, describe(*ally));
        }
        memory.target = ally;
    } else if (!chasingResources) {
        memory.target = chooseTarget(memory);
        if (memory.target && memory.position) {
            std::println("[{}] Objectif : {} en {} (distance {})", agentId,
                         wantedAt(*memory.target) ? "ressources" : "exploration", describe(*memory.target),
                         distance(*memory.position, *memory.target));
        }
    }

    if (const auto prey = nearestPrey(memory); prey && memory.position) {
        const bool resourceTarget = memory.target.and_then(wantedAt).has_value();
        if (!resourceTarget || distance(*memory.position, prey->second) <= distance(*memory.position, *memory.target)) {
            if (memory.target != prey->second) {
                std::println("[{}] Je chasse l'ennemi #{} en {}", agentId, prey->first, describe(prey->second));
            }
            memory.target = prey->second;
        }
    }

    if (const auto fight = allyFighting(memory)) {
        if (memory.target != fight) {
            std::println("[{}] Je rejoins un allie au combat en {}", agentId, describe(*fight));
        }
        memory.target = fight;
    }

    const auto direction = memory.target
        .and_then([&](const Point &target) { return stepToward(memory, target); })
        .or_else([this] {
            std::uniform_int_distribution<std::size_t> pick(0, directions.size() - 1);
            return std::optional{directions[pick(rng())]};
        })
        .value();

    memory.plannedMove = direction;
    look(agentId, direction);
}

void Claude::think(
    const std::size_t agentId,
    const network::Protocol::Response &response
) {
    auto &memory = m_memory[agentId];
    ++memory.clock;

    const auto payload = nlohmann::json::parse(response.payload, nullptr, false);
    const bool ok = response.header.type == network::Protocol::ResponseType::OK;
    const auto previously = getPreviously(agentId);

    if (!previously) {
        if (payload.is_object()) {
            memory.position = readPoint(payload.value("position", nlohmann::json{}));
        }
        decide(agentId, memory, std::nullopt);
        return;
    }

    if (!ok) {
        std::println(std::cerr, "[{}] KO: {}", agentId, response.payload);
    }

    if (const auto health = takeDamage(agentId)) {
        feelHealth(memory, *health);
    }

    try {
        if (previously->command != network::Protocol::MessageType::RITUAL && absorbRitualEvent(memory, payload)) {
            std::println("[{}] Rituel termine, niveau {}", agentId, memory.level);
        } else {
            remember(memory, *previously, ok, payload.is_object() ? payload : nlohmann::json::object());
        }
        if (const auto event = takeRitualEvent(agentId)) {
            absorbRitualEvent(memory, nlohmann::json::parse(*event, nullptr, false));
        }
        absorbRotten(memory, takeRotten(agentId));
    } catch (const nlohmann::json::exception &error) {
        std::println(std::cerr, "[{}] Unreadable response: {}", agentId, error.what());
    }

    decide(agentId, memory, previously->command);
}

}
