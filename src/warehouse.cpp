#include "warehouse.h"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <set>

namespace {
std::string now() {
    auto t = std::time(nullptr);
    std::ostringstream s;
    s << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S");
    return s.str();
}
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool validText(const std::string& s) {
    return !s.empty() && s.find_first_of("\r\n\t") == std::string::npos &&
           s.find_first_not_of(' ') != std::string::npos;
}
// UTF-8: считаем начальные байты символов, а не количество байтов строки.
std::size_t length(const std::string& s) {
    return std::count_if(s.begin(), s.end(), [](unsigned char ch){ return (ch & 0xC0) != 0x80; });
}
}
InventoryService::InventoryService(const std::string& file): repository(file) { state = repository.load(); }
Product& InventoryService::product(const std::string& sku) {
    for (auto& p : state.products) if (p.sku == sku) return p;
    throw std::runtime_error("Товар не найден");
}
void InventoryService::commit(const State& previous) {
    try { repository.saveAtomic(state); }
    catch (...) { state = previous; throw; }
}
void InventoryService::addProduct(const std::string& sku, const std::string& name, Quantity minimum) {
    require(validText(sku) && length(sku) <= 32, "Артикул: от 1 до 32 символов");
    require(validText(name) && length(name) <= 100, "Название: от 1 до 100 символов");
    require(minimum >= 0 && minimum <= MAX_QUANTITY, "Недопустимый минимальный остаток");
    for (const auto& p : state.products) require(p.sku != sku, "Артикул уже существует");
    auto previous = state;
    state.products.push_back({sku, name, 0, minimum});
    commit(previous);
}
void InventoryService::record(const std::string& sku, Quantity quantity, bool incoming, int orderId) {
    require(quantity > 0 && quantity <= MAX_QUANTITY, "Количество должно быть от 1 до 1000000000");
    auto& p = product(sku);
    if (incoming) require(p.stock <= MAX_QUANTITY - quantity, "Превышен предел остатка");
    else require(p.stock >= quantity, "Недостаточно товара");
    p.stock += incoming ? quantity : -quantity;
    state.movements.push_back({static_cast<int>(state.movements.size()) + 1, sku,
                              incoming ? "IN" : "OUT", quantity, now(), orderId});
}
void InventoryService::receive(const std::string& sku, Quantity quantity) {
    auto previous = state;
    try { record(sku, quantity, true); commit(previous); }
    catch (...) { state = previous; throw; }
}
void InventoryService::issue(const std::string& sku, Quantity quantity) {
    auto previous = state;
    try { record(sku, quantity, false); commit(previous); }
    catch (...) { state = previous; throw; }
}
void InventoryService::createOrder(const std::vector<OrderItem>& items) {
    require(!items.empty(), "Заказ не может быть пустым");
    std::set<std::string> seen;
    for (const auto& item : items) {
        product(item.sku);
        require(item.quantity > 0 && item.quantity <= MAX_QUANTITY, "Недопустимое количество");
        require(seen.insert(item.sku).second, "Повтор товара в заказе");
    }
    auto previous = state;
    state.orders.push_back({static_cast<int>(state.orders.size()) + 1, now(), false, items});
    commit(previous);
}
void InventoryService::receiveOrder(int id) {
    auto it = std::find_if(state.orders.begin(), state.orders.end(), [id](const Order& o){ return o.id == id; });
    require(it != state.orders.end(), "Заказ не найден");
    require(!it->received, "Заказ уже получен");
    auto previous = state;
    try {
        for (const auto& item : it->items) record(item.sku, item.quantity, true, id);
        it->received = true;
        commit(previous);
    } catch (...) { state = previous; throw; }
}
