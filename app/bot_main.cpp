#include <iostream>

import std;


class Test {
public:
    explicit Test(const int level) : m_level(level)  {}

    [[nodiscard]] int getLevel() const {
        return m_level;
    }

private:
    int m_level{0};
};

int main() {

    const auto ptr = std::make_shared<Test>(1);
    {
        if (const auto weak_ptr = std::weak_ptr(ptr); weak_ptr.lock()) {
            std::cout << ptr.use_count() << std::endl;
        }
    }
    std::cout << ptr.use_count() << std::endl;

    return EXIT_SUCCESS;
}
