#include "warehouse.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif

std::string input(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) throw std::runtime_error("Ввод завершён");
    return line;
}
Quantity number(const std::string& prompt) {
    auto line = input(prompt);
    std::istringstream s(line); Quantity n; char extra;
    if (!(s >> n) || (s >> extra)) throw std::runtime_error("Введите целое число");
    return n;
}
bool confirm() { return input("Подтвердить? 1 — да, другое — отмена: ") == "1"; }
void products(const State& state, const std::string& query = "", bool shortage = false) {
    bool found = false;
    for (const auto& p : state.products) {
        if (!query.empty() && p.sku != query && p.name.find(query) == std::string::npos) continue;
        if (shortage && p.stock >= p.minimum) continue;
        std::cout << p.sku << " | " << p.name << " | Остаток: " << p.stock << " | Минимум: " << p.minimum << '\n';
        found = true;
    }
    if (!found) std::cout << "Товары не найдены\n";
}
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8); SetConsoleOutputCP(CP_UTF8);
#endif
    try {
        InventoryService service(argc > 1 ? argv[1] : "data/warehouse.txt");
        while (std::cin) {
            std::cout << "\nkinso — Склад\n1. Добавить товар\n2. Приход\n3. Расход\n4. Остатки\n5. Поиск\n6. Журнал\n7. Создать заказ\n8. Список заказов\n9. Получить заказ\n0. Выход\n";
            try {
                auto choice = input("> ");
                if (choice == "0") break;
                if (choice == "1") {
                    auto sku = input("Артикул: "); auto name = input("Название: ");
                    auto minimum = number("Минимальный остаток: ");
                    if (confirm()) service.addProduct(sku, name, minimum); else continue;
                } else if (choice == "2" || choice == "3") {
                    auto sku = input("Артикул: "); auto quantity = number("Количество: ");
                    std::cout << (choice == "2" ? "Приход " : "Расход ") << sku << ": " << quantity << '\n';
                    if (!confirm()) continue;
                    if (choice == "2") service.receive(sku, quantity); else service.issue(sku, quantity);
                } else if (choice == "4") { products(service.data()); continue;
                } else if (choice == "5") { products(service.data(), input("Артикул или часть названия: ")); continue;
                } else if (choice == "6") {
                    for (const auto& m : service.data().movements) std::cout << m.id << " | " << m.time << " | " << m.sku << " | " << m.type << " | " << m.quantity << " | Заказ: " << m.orderId << '\n';
                    if (service.data().movements.empty()) std::cout << "Журнал пуст\n";
                    continue;
                } else if (choice == "7") {
                    std::cout << "Товары ниже минимума:\n"; products(service.data(), "", true);
                    std::vector<OrderItem> items;
                    while (true) {
                        auto sku = input("Артикул (пустая строка — закончить): ");
                        if (sku.empty()) break;
                        items.push_back({sku, number("Заказать штук: ")});
                    }
                    if (!confirm()) continue;
                    service.createOrder(items);
                } else if (choice == "8") {
                    for (const auto& o : service.data().orders) {
                        std::cout << "Заказ " << o.id << " | " << o.time << " | " << (o.received ? "Получен" : "Черновик") << '\n';
                        for (const auto& item : o.items) std::cout << "  " << item.sku << ": " << item.quantity << '\n';
                    }
                    if (service.data().orders.empty()) std::cout << "Заказов нет\n";
                    continue;
                } else if (choice == "9") {
                    auto id = number("Номер заказа: ");
                    bool found = false;
                    for (const auto& o : service.data().orders) if (o.id == id) {
                        found = true;
                        for (const auto& item : o.items) std::cout << item.sku << ": +" << item.quantity << '\n';
                    }
                    if (!found) throw std::runtime_error("Заказ не найден");
                    if (!confirm()) continue;
                    service.receiveOrder(static_cast<int>(id));
                } else { std::cout << "Нет такого пункта\n"; continue; }
                std::cout << "Готово. Изменения сохранены.\n";
            } catch (const std::exception& e) { std::cout << "Ошибка: " << e.what() << '\n'; }
        }
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
