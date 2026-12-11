#include "../header/vehicle.h"
#include "../header/levels.h"
#include <math.h>
#include <stdlib.h>
#include <GLFW/glfw3.h>

// Глобальный указатель на голову списка
Vehicle* vehicleList = NULL;

// --- ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ДЛЯ СПИСКА ---

// Добавление новой машины в начало списка
Vehicle* createVehicle(float x, float y, GLuint texID) {
    Vehicle* newV = (Vehicle*)malloc(sizeof(Vehicle));
    if (!newV) return NULL;

    newV->x = x;
    newV->y = y;
    newV->speed = 0.0f;
    newV->dirX = 0;
    newV->dirY = 0;
    newV->canTurn = 1;
    newV->texID = texID;

    newV->isExploding = false;
    newV->explosionTimer = 0.0f;

    // Вставка в начало двусвязного списка
    newV->prev = NULL;
    newV->next = vehicleList;
    if (vehicleList != NULL) {
        vehicleList->prev = newV;
    }
    vehicleList = newV;

    return newV;
}

// Удаление машины из памяти
void deleteVehicle(Vehicle* v) {
    if (!v) return;

    if (v->prev) v->prev->next = v->next;
    if (v->next) v->next->prev = v->prev;

    if (v == vehicleList) {
        vehicleList = v->next;
    }

    free(v);
}

// --- ЛОГИКА ---
bool isDirectionSafe(int gx, int gy, int dx, int dy);
void updateVehicles(float dt);

bool isDirectionSafe(int gx, int gy, int dx, int dy) {
    int cx = gx + dx;
    int cy = gy + dy;

    while (cx >= 0 && cx < MAP_WIDTH && cy >= 0 && cy < MAP_HEIGHT) {
        int tile = gameMap[cy][cx];

        if (tile == TILE_INTERSECT || tile == TILE_TRAFFIC_LIGHT_GREEN) {
            cx += dx; cy += dy; continue;
        }

        if (dx == 1 && tile == TILE_ROAD_RIGHT) return true;
        if (dx == -1 && tile == TILE_ROAD_LEFT) return true;
        if (dy == -1 && tile == TILE_ROAD_UP) return true;
        if (dy == 1 && tile == TILE_ROAD_DOWN) return true;
        if (tile == TILE_SPAWN) return true;

        return false;
    }
    return false;
}

// Хитбокс автомобиля
typedef struct {
    float x, y;
    float halfWidth, halfHeight;
} CarHitbox;

// Данные автомобиля для проверки столкновений
typedef struct {
    Vehicle* vehicle;
    CarHitbox body;
} CollisionData;

// Вспомогательный массив для проверки столкновений
static CollisionData* collisionData = NULL;
static size_t collisionCapacity = 0;

static CarHitbox getCarHitbox(const Vehicle* v) {
    // Границы кузова на текстурах 256x512, отрисованных на квадрате 55x55.
    bool secondCar = carTexCount > 1 && v->texID == carTextures[1];
    float halfLength = (secondCar ? 451.0f : 454.0f) * 55.0f / (2 * 512);
    float halfBreadth = (secondCar ? 99.0f : 112.0f) * 55.0f / (2 * 256);
    float forwardOffset = (secondCar ? 0.5f : 1.0f) * 55.0f / 512;
    float sideOffset = secondCar ? 5.5f * 55.0f / 256 : 0.0f;
    int dx = v->dirX, dy = v->dirY;
    if (dx == 0 && dy == 0) dx = 1; // Начальная ориентация в drawVehicle

    return (CarHitbox){
        v->x + dx * forwardOffset + dy * sideOffset,
        v->y + dy * forwardOffset - dx * sideOffset,
        dx ? halfLength : halfBreadth,
        dx ? halfBreadth : halfLength
    };
}

// Предварительное вычисление хитбоксов автомобилей
static size_t prepareCollisionData(void) {
    Vehicle* v = vehicleList;
    size_t count = 0;

    while (v != NULL) {

        // При необходимости увеличиваем размер массива
        if (count >= collisionCapacity) {
            size_t newCapacity = collisionCapacity ?
                collisionCapacity * 2 : 16;

            CollisionData* temp = (CollisionData*)realloc(
                collisionData, newCapacity * sizeof(CollisionData));

            if (!temp) exit(EXIT_FAILURE);

            collisionData = temp;
            collisionCapacity = newCapacity;
        }

        collisionData[count].vehicle = v;
        collisionData[count].body = getCarHitbox(v);

        count++;
        v = v->next;
    }

    return count;
}

static void moveVehicles(float dt) {
    float carLength = 55.0f;
    float halfCarLength = carLength / 2;
    float carLengthSq = carLength * carLength;

    Vehicle* v = vehicleList;
    while (v != NULL) {
        // Запоминаем следующую машину сразу, т.к. текущую можем удалить
        Vehicle* nextVehicle = v->next;

        if (v->isExploding) {
            v->explosionTimer -= dt;
            if (v->explosionTimer <= 0) {
                deleteVehicle(v); // Удаляем машину спустя секунду
            }
            v = nextVehicle;
            continue; // Пропускаем расчет движения для взрывающейся машины
        }

        int currGx = (int)(v->x / 40.0f);
        int currGy = (int)(v->y / 40.0f);

        // поиск светофора
        int mustStopForRed = 0;
        float distToStopLine = 10000.0f;
        int lookAheadCells = 5;

        for (int step = 1; step <= lookAheadCells; step++) {
            int checkGx = currGx + v->dirX * step;
            int checkGy = currGy + v->dirY * step;

            if (checkGx >= 0 && checkGx < MAP_WIDTH && checkGy >= 0 && checkGy < MAP_HEIGHT) {
                int tile = gameMap[checkGy][checkGx];
                if (tile == TILE_TRAFFIC_LIGHT_RED || tile == TILE_TRAFFIC_LIGHT_YELLOW) {
                    mustStopForRed = 1;
                    float stopLine = 0.0f;
                    float dist = 0.0f;

                    if (v->dirX > 0) { stopLine = checkGx * 40.0f; dist = stopLine - (v->x + halfCarLength); }
                    else if (v->dirX < 0) { stopLine = (checkGx + 1) * 40.0f; dist = (v->x - halfCarLength) - stopLine; }
                    else if (v->dirY > 0) { stopLine = checkGy * 40.0f; dist = stopLine - (v->y + halfCarLength); }
                    else if (v->dirY < 0) { stopLine = (checkGy + 1) * 40.0f; dist = (v->y - halfCarLength) - stopLine; }

                    if (dist > -5.0f && dist < distToStopLine) distToStopLine = (dist > 0.0f) ? dist : 0.0f;
                    break;
                }
            }
        }

        // Расстояние до ближайших машин
        float distToCar = 10000.0f;
        float minDistSq = -1.0f;
        Vehicle* other = vehicleList;

        while (other != NULL) {
            if (v == other) { other = other->next; continue; }

            if (v->dirX != other->dirX || v->dirY != other->dirY) {
                other = other->next;
                continue;
            }

            float dx = other->x - v->x;
            float dy = other->y - v->y;

            if ((v->dirX > 0 && dx > 0 && fabsf(dy) < 15.0f) ||
                (v->dirX < 0 && dx < 0 && fabsf(dy) < 15.0f) ||
                (v->dirY > 0 && dy > 0 && fabsf(dx) < 15.0f) ||
                (v->dirY < 0 && dy < 0 && fabsf(dx) < 15.0f)) {

                // Сравниваем квадраты расстояний
                float distSq = dx * dx + dy * dy;

                if (distSq <= carLengthSq) {
                    minDistSq = 0.0f;
                    break;
                }

                if (minDistSq < 0.0f || distSq < minDistSq)
                    minDistSq = distSq;
            }

            other = other->next;
        }

        // Вычисляем расстояние только до ближайшей машины
        if (minDistSq == 0.0f) {
            distToCar = 0.0f;
        }
        else if (minDistSq > 0.0f) {
            float dist = sqrtf(minDistSq) - carLength;
            distToCar = (dist > 0.0f) ? dist : 0.0f;
        }

        // Скорость и ускорение
        float desiredSpeed = VEHICLE_MAX_SPEED;
        float obstacleDist = distToCar;
        if (mustStopForRed && distToStopLine < obstacleDist) obstacleDist = distToStopLine;

        if (obstacleDist < 200.0f) {
            float maxSafe = sqrtf(VEHICLE_DECELERATION * obstacleDist);
            if (maxSafe < desiredSpeed) desiredSpeed = maxSafe;
        }
        if (obstacleDist <= 1.0f) desiredSpeed = 0.0f;

        if (v->speed < desiredSpeed) {
            v->speed += VEHICLE_ACCELERATION * dt;
            if (v->speed > desiredSpeed) v->speed = desiredSpeed;
        }
        else if (v->speed > desiredSpeed) {
            v->speed -= VEHICLE_DECELERATION * dt;
            if (v->speed < desiredSpeed) v->speed = desiredSpeed;
        }

        //  Движение и удаление
        float move = v->speed * dt;
        float prevX = v->x, prevY = v->y;
        v->x += v->dirX * move;
        v->y += v->dirY * move;

        int gx = (int)(v->x / 40.0f);
        int gy = (int)(v->y / 40.0f);

        if (gx < 0 || gx >= MAP_WIDTH || gy < 0 || gy >= MAP_HEIGHT || gameMap[gy][gx] == TILE_GRASS) {
            deleteVehicle(v);
            carsPassedCount++;
            v = nextVehicle;
            continue;
        }

        // Повороты и центрирование
        int tile = gameMap[gy][gx];
        float centerX = (float)gx * 40.0f + 20.0f;
        float centerY = (float)gy * 40.0f + 20.0f;

        if (tile != TILE_INTERSECT) v->canTurn = 1;

        int crossedCenter = 0;
        if (v->dirX == 0 && v->dirY == 0) crossedCenter = 1;
        else if (v->dirX > 0 && prevX <= centerX && v->x >= centerX) crossedCenter = 1;
        else if (v->dirX < 0 && prevX >= centerX && v->x <= centerX) crossedCenter = 1;
        else if (v->dirY > 0 && prevY <= centerY && v->y >= centerY) crossedCenter = 1;
        else if (v->dirY < 0 && prevY >= centerY && v->y <= centerY) crossedCenter = 1;

        if (crossedCenter) {
            // Остаток шага после центра проходим уже по новой полосе.
            float remaining = (v->x - centerX) * v->dirX + (v->y - centerY) * v->dirY;
            v->x = centerX; v->y = centerY;
            if (tile == TILE_ROAD_RIGHT) { v->dirX = 1; v->dirY = 0; }
            else if (tile == TILE_ROAD_LEFT) { v->dirX = -1; v->dirY = 0; }
            else if (tile == TILE_ROAD_UP) { v->dirX = 0; v->dirY = -1; }
            else if (tile == TILE_ROAD_DOWN) { v->dirX = 0; v->dirY = 1; }
            else if ((tile == TILE_INTERSECT || tile == TILE_SPAWN) && v->canTurn) {
                // Сначала проверяем возможность движения прямо
                bool canGoStraight = (v->dirX != 0 || v->dirY != 0) &&
                    isDirectionSafe(gx, gy, v->dirX, v->dirY);

                // Если движение прямо невозможно, ищем другой путь
                if (!canGoStraight) {

                    static const int possibleDirs[4][2] = {
                        {1,0}, {-1,0}, {0,1}, {0,-1}
                    };

                    int validIndices[4];
                    int validCount = 0;

                    for (int d = 0; d < 4; d++) {
                        int vx = possibleDirs[d][0];
                        int vy = possibleDirs[d][1];

                        // Исключаем движение назад
                        if (vx == -v->dirX && vy == -v->dirY)
                            continue;

                        // Прямое направление уже проверено
                        if (vx == v->dirX && vy == v->dirY)
                            continue;

                        if (isDirectionSafe(gx, gy, vx, vy)) {
                            validIndices[validCount] = d;
                            validCount++;
                        }
                    }

                    if (validCount > 0) {
                        int choiceIndex = validIndices[rand() % validCount];

                        v->dirX = possibleDirs[choiceIndex][0];
                        v->dirY = possibleDirs[choiceIndex][1];
                        v->canTurn = 0;
                    }
                }
            }
            v->x += v->dirX * remaining;
            v->y += v->dirY * remaining;
        }

        v = nextVehicle; // Переходим к следующей машине в списке
    }
}

static void checkVehicleCollisions(void) {
    if (!vehicleList || !vehicleList->next) return;

    // Вычисляем хитбоксы всех автомобилей
    size_t count = prepareCollisionData();

    // Проверяем столкновения по готовым данным
    for (size_t i = 0; i < count; i++) {
        Vehicle* v = collisionData[i].vehicle;
        CarHitbox body = collisionData[i].body;

        for (size_t j = i + 1; j < count; j++) {
            Vehicle* other = collisionData[j].vehicle;

            if (v->isExploding && other->isExploding) continue;

            CarHitbox otherBody = collisionData[j].body;

            if (fabsf(body.x - otherBody.x) >= body.halfWidth + otherBody.halfWidth ||
                fabsf(body.y - otherBody.y) >= body.halfHeight + otherBody.halfHeight) continue;

            v->isExploding = other->isExploding = true;
            v->explosionTimer = other->explosionTimer = 1.0f;
            v->speed = other->speed = 0.0f;

            if (currentLevel != 0) lives--;
        }
    }
}

void updateVehicles(float dt) {
    // За шаг машина проходит не больше четверти клетки и не пропускает центр поворота.
    int steps = (int)ceilf(dt * VEHICLE_MAX_SPEED / (GRID_SIZE * 0.25f));
    if (steps < 1) steps = 1;
    float stepTime = dt / steps;
    for (int i = 0; i < steps && vehicleList; i++) {
        moveVehicles(stepTime);
        checkVehicleCollisions();
    }
}

bool isSpawnAreaClear(float sx, float sy) {
    float safeDistSq = 65.0f * 65.0f;
    Vehicle* curr = vehicleList;
    while (curr != NULL) {
        float dx = curr->x - sx;
        float dy = curr->y - sy;
        if ((dx * dx + dy * dy) < safeDistSq) return false;
        curr = curr->next;
    }
    return true;
}

void spawnLogic(float dt) {
    if (isPauseMode) return;

    int count;
    const MapCell* cells = getSpawnCells(&count);

    // Обходим только клетки, в которых стоят спавнеры
    for (int i = 0; i < count; i++) {
        int x = cells[i].x;
        int y = cells[i].y;

        spawnTimers[y][x] -= dt;

        // Если время ожидания вышло
        if (spawnTimers[y][x] <= 0.0f) {
            float targetX = (float)x * 40.0f + 20.0f;
            float targetY = (float)y * 40.0f + 20.0f;

            if (isSpawnAreaClear(targetX, targetY)) {
                GLuint tex = carTextures[rand() % carTexCount];
                createVehicle(targetX, targetY, tex);

                float minD = spawnMinDelay[y][x];
                float maxD = spawnMaxDelay[y][x];

                // Проверяем уровень и координаты (вертикальная дорога)
                if (currentLevel == 1 && y == 17 && x == 16) {

                    // Если эта машина не была бонуской, даем шанс на додеп
                    if (isBonusPending[y][x] == 0 && (rand() % 100) < 50) {
                        spawnTimers[y][x] = 1.0f;
                        isBonusPending[y][x] = 1; // Помечаем, что бонус выдан
                    }
                    else {
                        // Если бонус не выпал или это уже был бонус — ставим обычную задержку
                        spawnTimers[y][x] = minD + (float)rand() / RAND_MAX * (maxD - minD);
                        isBonusPending[y][x] = 0; // Сбрасываем флаг
                    }

                }
                else {
                    // Обычная логика для остальных случаев
                    spawnTimers[y][x] = (currentLevel == 0) ? 1.0f : (minD + (float)rand() / RAND_MAX * (maxD - minD));
                    isBonusPending[y][x] = 0;
                }
            }
        }
    }
}

void clearAllVehicles(void) {
    Vehicle* curr = vehicleList;
    while (curr != NULL) {
        Vehicle* next = curr->next;
        free(curr);
        curr = next;
    }
    vehicleList = NULL;

    // Освобождаем массив данных столкновений
    free(collisionData);
    collisionData = NULL;
    collisionCapacity = 0;
}
