#pragma once
typedef int gpio_num_t;
inline int gpio_get_level(gpio_num_t) { return 1; }
inline void gpio_hold_en(gpio_num_t) {}
inline void gpio_hold_dis(gpio_num_t) {}
inline void gpio_deep_sleep_hold_en() {}
inline void gpio_deep_sleep_hold_dis() {}
