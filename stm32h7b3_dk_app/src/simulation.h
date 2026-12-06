/* RideCast H7 offline UI simulator. */
#ifndef RIDECAST_SIMULATION_H
#define RIDECAST_SIMULATION_H
#include <stdint.h>
#include <stdbool.h>
enum sim_event { SIM_PLAY, SIM_SMS, SIM_PRIORITY, SIM_CALL, SIM_END, SIM_NEXT };
struct sim_values { unsigned rpm, fuel, gear, battery, minute, odo_tenths, turn; };
extern struct sim_values sim_values;
void simulation_init(void);
void simulation_tick(void);
/* Called only from the LVGL-locked application context. */
void dashboard_sim_init(void);
void dashboard_sim_event(enum sim_event event);
#endif
