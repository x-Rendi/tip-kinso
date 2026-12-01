#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

using Quantity = std::int64_t;
constexpr Quantity MAX_QUANTITY = 1000000000;
struct Product { std::string sku, name; Quantity stock = 0, minimum = 0; };
struct Movement { int id; std::string sku, type; Quantity quantity; std::string time; int orderId = 0; };
struct OrderItem { std::string sku; Quantity quantity; };
struct Order { int id; std::string time; bool received = false; std::vector<OrderItem> items; };
struct State { std::vector<Product> products; std::vector<Movement> movements; std::vector<Order> orders; };

class FileRepository {
    std::string path;
public:
    explicit FileRepository(std::string file): path(std::move(file)) {}
    State load() const;
    void saveAtomic(const State& state) const;
};

class InventoryService {
    State state;
    FileRepository repository;
    Product& product(const std::string& sku);
    void record(const std::string& sku, Quantity quantity, bool incoming, int orderId = 0);
    void commit(const State& previous);
public:
    explicit InventoryService(const std::string& file);
    const State& data() const { return state; }
    void addProduct(const std::string& sku, const std::string& name, Quantity minimum);
    void receive(const std::string& sku, Quantity quantity);
    void issue(const std::string& sku, Quantity quantity);
    void createOrder(const std::vector<OrderItem>& items);
    void receiveOrder(int id);
};
