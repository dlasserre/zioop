#include "zioop/game/resource.hpp"
#include "zioop/game/apple.hpp"
#include "zioop/game/cake.hpp"
#include "zioop/game/meat.hpp"
#include "zioop/game/water.hpp"

namespace game {

    std::unique_ptr<Resource> Resource::create(core::Type type) {
        static constexpr std::array factories{
            &make<Apple>,
            &make<Meat>,
            &make<Cake>,
            &make<Water>,
        };

        const auto index = static_cast<std::size_t>(type);

        if (index >= factories.size()) {
            return nullptr;
        }

        return factories[index]();
    }
}
