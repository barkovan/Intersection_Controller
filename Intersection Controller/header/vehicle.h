#ifndef VEHICLE_H
#define VEHICLE_H

#include "common.h"

// 1 — замеры этапов updateVehicles, 0 — только общие замеры в main.c.
#ifndef DETAILED_PROFILING
#define DETAILED_PROFILING 1
#endif

Vehicle* createVehicle(float x, float y, GLuint texID);
void deleteVehicle(Vehicle* v);
void clearAllVehicles(void);

void spawnLogic(float deltaTime);
void updateVehicles(float deltaTime);
#if DETAILED_PROFILING
void printAndResetVehicleProfile(int measuredFrames);
#endif

#endif
