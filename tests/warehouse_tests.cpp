#include "warehouse.h"
#include <filesystem>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

void check(bool value) { if (!value) throw std::runtime_error("Test failed"); }
template<class F> void rejects(F action) {
    bool caught = false;
    try { action(); } catch (const std::exception&) { caught = true; }
    check(caught);
}
int main() {
    auto folder = std::filesystem::temp_directory_path() / ("kinso-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(folder);
    try {
        auto file = (folder / "warehouse.txt").string();
        InventoryService s(file);
        s.addProduct("A", "Cable", 5);
        rejects([&]{ s.addProduct("A", "Duplicate", 0); });
        s.receive("A", 10); s.issue("A", 8);
        rejects([&]{ s.issue("A", 3); });
        rejects([&]{ s.receive("A", 0); });
        check(s.data().products[0].stock == 2 && s.data().movements.size() == 2);
        s.createOrder({{"A",3}});
        check(s.data().products[0].stock == 2);
        s.receiveOrder(1);
        rejects([&]{ s.receiveOrder(1); });
        rejects([&]{ s.createOrder({{"A",1},{"A",2}}); });
        InventoryService loaded(file);
        check(loaded.data().products[0].stock == 5 && loaded.data().orders[0].received);
        s.addProduct("B", "Full", 0); s.receive("B", MAX_QUANTITY);
        s.createOrder({{"A",1},{"B",1}});
        rejects([&]{ s.receiveOrder(2); });
        check(s.data().products[0].stock == 5 && !s.data().orders[1].received);
        // Запись временного файла невозможна: проверяем откат в памяти.
        std::filesystem::create_directory(file + ".tmp");
        rejects([&]{ s.receive("A",1); });
        check(s.data().products[0].stock == 5);
        std::ofstream(folder / "broken.txt") << "KINSO 1\nP broken";
        rejects([&]{ InventoryService bad((folder / "broken.txt").string()); });
        std::filesystem::remove_all(folder);
        std::cout << "All tests passed\n";
    } catch (...) { std::filesystem::remove_all(folder); throw; }
}
