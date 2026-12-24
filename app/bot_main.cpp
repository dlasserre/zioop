#include <iostream>

import std;

static int s_AllocationCount = 0;
static int s_CopyCount       = 0;
static int s_MoveCount       = 0;

void* operator new (const std::size_t size) {
    if (void* ptr = std::malloc(size == 0 ? 1 : size)) {
        ++s_AllocationCount;
        return ptr;
    }

    throw std::bad_alloc{};
}

void operator delete(void* Block) noexcept {
    std::free(Block);
}

namespace {

    struct Data {
        int value{};

        Data() = default;

        explicit Data(const int value) :
            value(value) {}

        Data (const Data& other) :
            value(other.value) {
                s_CopyCount++;
        }

        Data (Data&& other)  noexcept :
            value(other.value) {
            s_MoveCount++;
        }
    };

    void debugVectorContent(const std::vector<Data>& data) {
        if (data.empty()) {
            return;
        }
        std::string elements{};
        for (int i = 0; i < data.size(); i++) {
            std::format_to(std::back_inserter(elements), "{}", data[i].value);
            if (i < data.size() - 1) {
                std::format_to(std::back_inserter(elements), ", ");
            }
        }

        std::println(
            "Size: {} \nElements: {{ {} }} \nTotal allocations: {} \nTotal copies: {} \n",
            data.size(),
            elements,
            s_AllocationCount,
            s_CopyCount
        );
    }
}

int main() {
    int a{10};

    if (a > 10) {
        std::cout << "Superieur a 10\n";
    } else {
        std::cout << "Inférieur a 0\n";
    }

    std::cout << std::endl;

    return EXIT_SUCCESS;
}























