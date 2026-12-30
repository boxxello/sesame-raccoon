#pragma once
// A servo on MCPWM, the other PWM of the chip: all 8 LEDC channels belong to the legs. Up to three of these.
#if __has_include("driver/mcpwm_prelude.h")
#include "driver/mcpwm_prelude.h"
#define SERVO_MCPWM 1
#endif

struct ServoPwm {
#ifdef SERVO_MCPWM
  mcpwm_cmpr_handle_t compare = nullptr;
  mcpwm_gen_handle_t output = nullptr;
  mcpwm_timer_handle_t timer = nullptr;

  bool begin(int pin) {
    if (output) return true;
    mcpwm_oper_handle_t oper = nullptr;
    mcpwm_timer_config_t t = {};
    t.clk_src = MCPWM_TIMER_CLK_SRC_DEFAULT;
    t.resolution_hz = 1000000;  // 1 tick = 1 us
    t.count_mode = MCPWM_TIMER_COUNT_MODE_UP;
    t.period_ticks = 20000;
    t.flags.update_period_on_empty = true;
    mcpwm_operator_config_t o = {};
    mcpwm_comparator_config_t c = {};
    c.flags.update_cmp_on_tez = true;  // a new angle starts with the next pulse, never half a pulse
    mcpwm_generator_config_t g = {};
    g.gen_gpio_num = (decltype(g.gen_gpio_num))pin;
    mcpwm_gen_handle_t out = nullptr;
    if (mcpwm_new_timer(&t, &timer) != ESP_OK || mcpwm_new_operator(&o, &oper) != ESP_OK ||
        mcpwm_operator_connect_timer(oper, timer) != ESP_OK || mcpwm_new_comparator(oper, &c, &compare) != ESP_OK ||
        mcpwm_new_generator(oper, &g, &out) != ESP_OK)
      return false;
    mcpwm_generator_set_action_on_timer_event(
        out, MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, MCPWM_TIMER_EVENT_EMPTY, MCPWM_GEN_ACTION_HIGH));
    mcpwm_generator_set_action_on_compare_event(
        out, MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, compare, MCPWM_GEN_ACTION_LOW));
    mcpwm_generator_set_force_level(out, 0, true);
    if (mcpwm_timer_enable(timer) != ESP_OK || mcpwm_timer_start_stop(timer, MCPWM_TIMER_START_NO_STOP) != ESP_OK)
      return false;
    output = out;
    return true;
  }

  void send(int us) {  // microseconds, 0 = no pulses, the motor is limp
    if (!output) return;
    if (us) mcpwm_comparator_set_compare_value(compare, us);
    mcpwm_generator_set_force_level(output, us ? -1 : 0, true);
  }

  void sparse(bool yes) {  // a pulse every 60 ms and not every 20: it pushes less
    if (output && yes != few && mcpwm_timer_set_period(timer, yes ? 60000 : 20000) == ESP_OK) few = yes;
  }
  bool few = false;
#else  // on the PC
  bool begin(int) { return true; }
  void send(int) {}
  void sparse(bool) {}
#endif
};
