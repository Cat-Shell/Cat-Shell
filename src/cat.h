#ifndef CAT_H
#define CAT_H

#include <chrono>
#include <filesystem>

struct Cat {

    int satiety = 100;
    int happiness = 100;
    int energy = 100;

};

extern Cat cat;
extern std::chrono::steady_clock::time_point last_cat_update;

std::filesystem::path cat_home_dir();
void update_cat();
void load_cat_state();
void save_cat_state();
void print_cat_status();

#endif // CAT_H
