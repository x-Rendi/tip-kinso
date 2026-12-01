#include "warehouse.h"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;
State FileRepository::load() const {
    if (!fs::exists(path)) return {};
    std::ifstream in(path);
    auto bad = [] { throw std::runtime_error("Файл данных повреждён или недоступен. Исходный файл не изменён."); };
    std::string header;
    if (!std::getline(in, header) || header != "KINSO 1") bad();
    State state;
    std::string tag;
    std::set<std::string> skus;
    while (in >> tag) {
        if (tag == "P") {
            Product p;
            if (!(in >> std::quoted(p.sku) >> std::quoted(p.name) >> p.stock >> p.minimum)) bad();
            if (p.sku.empty() || p.name.empty() || !skus.insert(p.sku).second || p.stock < 0 || p.stock > MAX_QUANTITY || p.minimum < 0 || p.minimum > MAX_QUANTITY) bad();
            state.products.push_back(p);
        } else if (tag == "M") {
            Movement m;
            if (!(in >> m.id >> std::quoted(m.sku) >> m.type >> m.quantity >> std::quoted(m.time) >> m.orderId)) bad();
            if (m.id != static_cast<int>(state.movements.size())+1 || !skus.count(m.sku) || (m.type != "IN" && m.type != "OUT") || m.quantity <= 0 || m.quantity > MAX_QUANTITY) bad();
            state.movements.push_back(m);
        } else if (tag == "O") {
            Order o; int status; std::size_t count;
            if (!(in >> o.id >> std::quoted(o.time) >> status >> count)) bad();
            if (o.id != static_cast<int>(state.orders.size())+1 || status < 0 || status > 1 || count == 0 || count > state.products.size()) bad();
            o.received = status == 1;
            std::set<std::string> seen;
            for (std::size_t i=0; i<count; ++i) {
                OrderItem item;
                if (!(in >> std::quoted(item.sku) >> item.quantity)) bad();
                if (!skus.count(item.sku) || !seen.insert(item.sku).second || item.quantity <= 0 || item.quantity > MAX_QUANTITY) bad();
                o.items.push_back(item);
            }
            state.orders.push_back(o);
        } else if (tag == "END") {
            in >> std::ws;
            if (!in.eof()) bad();
            return state;
        } else bad();
    }
    bad();
    return {};
}
void FileRepository::saveAtomic(const State& state) const {
    fs::path file(path);
    if (!file.parent_path().empty()) fs::create_directories(file.parent_path());
    auto temporary = file; temporary += ".tmp";
    std::ofstream out(temporary, std::ios::trunc);
    out << "KINSO 1\n";
    for (const auto& p : state.products) out << "P " << std::quoted(p.sku) << ' ' << std::quoted(p.name) << ' ' << p.stock << ' ' << p.minimum << '\n';
    for (const auto& m : state.movements) out << "M " << m.id << ' ' << std::quoted(m.sku) << ' ' << m.type << ' ' << m.quantity << ' ' << std::quoted(m.time) << ' ' << m.orderId << '\n';
    for (const auto& o : state.orders) {
        out << "O " << o.id << ' ' << std::quoted(o.time) << ' ' << o.received << ' ' << o.items.size() << '\n';
        for (const auto& item : o.items) out << std::quoted(item.sku) << ' ' << item.quantity << '\n';
    }
    out << "END\n";
    out.flush();
    if (!out) throw std::runtime_error("Не удалось записать файл данных");
    out.close();
    if (!out) throw std::runtime_error("Не удалось закрыть файл данных");
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Не удалось заменить файл данных");
#else
    fs::rename(temporary, file);
#endif
}
