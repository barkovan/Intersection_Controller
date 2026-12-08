#include "../header/common.h"
#include "../header/vehicle.h"
#include "../header/levels.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>

#include <io.h>
#include <limits.h>

#define LEGACY_CAR_SLOTS 20

typedef struct {
    float x, y;
    float speed;
    int dirX, dirY;
    int canTurn;
} SavedVehicle;

// Структура для сохранения
typedef struct {
    int level;
    float gameTimer;
    int carsPassed;
    int lives;
    int map[MAP_HEIGHT][MAP_WIDTH];
    float trafficTimer[MAP_HEIGHT][MAP_WIDTH];
    bool  yellowToGreenMap[MAP_HEIGHT][MAP_WIDTH];
    float spawnTimersMap[MAP_HEIGHT][MAP_WIDTH];
    int vehicleCount;
    SavedVehicle vehicles[LEGACY_CAR_SLOTS];
} GameSave;

void saveGame(const char* filename) {
    if (!filename || !*filename) return;
    char tempName[MAX_PATH];
    int length = snprintf(tempName, sizeof(tempName), "%s.tmp", filename);
    if (length < 0 || (size_t)length >= sizeof(tempName)) return;

    FILE* f = fopen(tempName, "wb");
    if (!f) return;

    GameSave save;
    memset(&save, 0, sizeof(GameSave));

    // 1. Сохраняем общие параметры
    save.level = currentLevel;
    save.gameTimer = gameTimer;
    save.carsPassed = carsPassedCount;
    save.lives = lives;

    // 2. Копируем карту и таймеры
    memcpy(save.map, gameMap, sizeof(gameMap));
    memcpy(save.trafficTimer, trafficLightTimer, sizeof(trafficLightTimer));
    memcpy(save.yellowToGreenMap, yellowToGreen, sizeof(yellowToGreen));
    memcpy(save.spawnTimersMap, spawnTimers, sizeof(spawnTimers));

    Vehicle* curr = vehicleList;
    while (curr && save.vehicleCount < LEGACY_CAR_SLOTS) {
        save.vehicles[save.vehicleCount++] = (SavedVehicle){ curr->x, curr->y,
            curr->speed, curr->dirX, curr->dirY, curr->canTurn };
        curr = curr->next;
    }
    bool written = true;
    for (Vehicle* v = curr; v; v = v->next) {
        if (save.vehicleCount == INT_MAX) {
            written = false;
            break;
        }
        save.vehicleCount++;
    }
    if (written) written = fwrite(&save, sizeof(save), 1, f) == 1;
    while (written && curr) {
        SavedVehicle car = { curr->x, curr->y, curr->speed, curr->dirX, curr->dirY, curr->canTurn };
        written = fwrite(&car, sizeof(car), 1, f) == 1;
        curr = curr->next;
    }
    if (fclose(f) != 0) written = false;
    if (!written || !MoveFileExA(tempName, filename, MOVEFILE_REPLACE_EXISTING)) {
        remove(tempName);
    }
}

bool loadGame(const char* filename) {
    if (!filename || !*filename) return false;
    FILE* f = fopen(filename, "rb");
    if (!f) return false;

    GameSave save;
    if (fread(&save, sizeof(save), 1, f) != 1 || save.vehicleCount < 0 ||
        save.level < 0 || save.level > 3 || save.carsPassed < 0 ||
        !isfinite(save.gameTimer) || save.gameTimer < 0 || save.gameTimer >= 2147483648.0f ||
        (save.vehicleCount && (carTexCount <= 0 ||
        (size_t)carTexCount > sizeof(carTextures) / sizeof(carTextures[0])))) {
        fclose(f);
        return false;
    }

    int extra = save.vehicleCount > LEGACY_CAR_SLOTS ? save.vehicleCount - LEGACY_CAR_SLOTS : 0;
    long long expectedSize = (long long)sizeof(save) + (long long)extra * (long long)sizeof(SavedVehicle);
    if (_filelengthi64(_fileno(f)) != expectedSize) {
        fclose(f);
        return false;
    }

    Vehicle* oldList = vehicleList;
    Vehicle* tail = NULL;
    vehicleList = NULL;
    for (int i = 0; i < save.vehicleCount; i++) {
        SavedVehicle car;
        if (i < LEGACY_CAR_SLOTS) car = save.vehicles[i];
        else if (fread(&car, sizeof(car), 1, f) != 1) goto invalid;

        if (!isfinite(car.x) || car.x <= -GRID_SIZE || car.x >= VIRTUAL_WIDTH ||
            !isfinite(car.y) || car.y <= -GRID_SIZE || car.y >= VIRTUAL_HEIGHT ||
            !isfinite(car.speed) || car.speed < 0 || car.speed > VEHICLE_MAX_SPEED ||
            car.dirX < -1 || car.dirX > 1 || car.dirY < -1 || car.dirY > 1 ||
            (car.dirX && car.dirY)) goto invalid;

        GLuint tex = carTextures[rand() % carTexCount];
        Vehicle* v = createVehicle(car.x, car.y, tex);
        if (!v) goto invalid;
        v->speed = car.speed;
        v->dirX = car.dirX;
        v->dirY = car.dirY;
        v->canTurn = car.canTurn;
        if (tail) {
            vehicleList = v->next;
            vehicleList->prev = NULL;
            tail->next = v;
            v->prev = tail;
            v->next = NULL;
        }
        tail = v;
    }
    fclose(f);

    Vehicle* loadedList = vehicleList;
    vehicleList = oldList;
    clearAllVehicles();
    vehicleList = loadedList;

    // 2. Восстанавливаем общие параметры и ставим паузу
    currentLevel = save.level;
    gameTimer = save.gameTimer;
    carsPassedCount = save.carsPassed;
    lives = save.lives;
    isPauseMode = 1;

    // 3. Восстанавливаем карту
    memcpy(gameMap, save.map, sizeof(gameMap));
    memcpy(trafficLightTimer, save.trafficTimer, sizeof(trafficLightTimer));
    memcpy(yellowToGreen, save.yellowToGreenMap, sizeof(yellowToGreen));
    memcpy(spawnTimers, save.spawnTimersMap, sizeof(spawnTimers));

    // Карта из сохранения уже загружена — берём координаты из неё.
    rebuildMapCellLists();

    return true;

invalid:
    fclose(f);
    clearAllVehicles();
    vehicleList = oldList;
    return false;
}