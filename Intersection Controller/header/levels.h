#ifndef LEVELS_H
#define LEVELS_H

// Функция для загрузки конкретного уровня или очистки для песочницы
void startLevel(int levelId);
void loadLevel(int levelId);
void rebuildMapCellLists(void);  // Обновляет списки спавнеров и светофоров.

typedef struct {
    int x;
    int y;
} MapCell;

// Возвращает список спавнеров и записывает их количество в count.
const MapCell* getSpawnCells(int* count);

// Возвращает координаты всех светофоров на текущей карте.
const MapCell* getLightCells(int* count);

#endif