#include "warehouse.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
int main() {
    using Clock = std::chrono::steady_clock;
    State state;
    for (int i=0;i<1000;++i) state.products.push_back({"SKU-"+std::to_string(i),"Product "+std::to_string(i),100,5});
    for (int i=0;i<10000;++i) state.movements.push_back({i+1,"SKU-"+std::to_string(i%1000),"IN",10,"2026-12-02 12:00:00",0});
    for (int i=0;i<1000;++i) state.orders.push_back({i+1,"2026-12-02 12:00:00",false,{{"SKU-"+std::to_string(i),3}}});
    auto dir = std::filesystem::temp_directory_path() / ("kinso-perf-"+std::to_string(Clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    FileRepository repository((dir/"warehouse.txt").string());
    std::cout << "run,search_ms,list_ms,save_ms,load_ms\n";
    try {
        for(int run=1;run<=10;++run) {
            auto start=Clock::now();
            std::string found;
            for(const auto& p:state.products) if(p.sku=="SKU-999") found=p.name;
            auto searched=Clock::now();
            std::ostringstream listing;
            for(const auto& p:state.products) listing << p.sku << " | " << p.name << " | " << p.stock << " | " << p.minimum << '\n';
            auto listed=Clock::now();
            repository.saveAtomic(state);
            auto saved=Clock::now();
            auto loaded=repository.load();
            auto end=Clock::now();
            auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
            double search=ms(start,searched), list=ms(searched,listed), save=ms(listed,saved);
            if(found.empty() || listing.str().empty() || loaded.products.size()!=1000 || loaded.movements.size()!=10000 || loaded.orders.size()!=1000) throw std::runtime_error("Invalid benchmark data");
            std::cout<<run<<','<<search<<','<<list<<','<<save<<','<<ms(saved,end)<<'\n';
            if(search>1000 || list>1000 || save>3000) throw std::runtime_error("NFR-01 limit exceeded");
        }
        std::filesystem::remove_all(dir);
    } catch(...) { std::filesystem::remove_all(dir); throw; }
}
