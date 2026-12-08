#define _CRT_SECURE_NO_WARNINGS

#include <glad/glad.h>

#include "../header/render.h"
#include "../header/common.h"
#include "../header/levels.h"

#include <windows.h>
#include <stdio.h> 
#include <string.h>
#include <math.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../header/stb_image.h"

// ========== ЗАГРУЗКА ТЕКСТУР ==========

// Загружает PNG-файл, возвращает ID текстуры OpenGL
GLuint loadTexture(const char* filename) {
    int width, height, channels;
    unsigned char* data = stbi_load(filename, &width, &height, &channels, 4);
    if (!data) {
        printf("Failed to load texture: %s\n", filename);
        return 0;
    }

    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(data);
    printf("Loaded texture: %s (%dx%d)\n", filename, width, height);
    return textureID;
}

// ========== ШРИФТЫ ==========

#define BASE_TITLE_SIZE 130
#define BASE_TEXT_SIZE 30
#define BASE_HOV_TEXT_SIZE 40

// Функция создания шрифта
GLuint buildFont(const char* name, int size, int weight) {
    GLuint base = glGenLists(256);
    HFONT font = CreateFont(size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, TEXT("Arial"));

    if (strcmp(name, "Beat Mark") == 0) {
        font = CreateFont(size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, TEXT("Beat Mark"));
    }

    HDC hdc = wglGetCurrentDC();
    SelectObject(hdc, font);
    wglUseFontBitmaps(hdc, 0, 256, base);
    DeleteObject(font);
    return base;
}

void update_all_fonts() {
    // 1. Удаляем старые списки, если они были созданы
    if (fontBaseTitle) glDeleteLists(fontBaseTitle, 256);
    if (fontBase)      glDeleteLists(fontBase, 256);
    if (fontBaseHov)   glDeleteLists(fontBaseHov, 256);

    // 2. Создаем заново с новым размером
    fontBaseTitle = buildFont("Beat Mark", (int)(BASE_TITLE_SIZE * fontScale), FW_BOLD);
    fontBase = buildFont("Arial", (int)(BASE_TEXT_SIZE * fontScale), FW_BOLD);
    fontBaseHov = buildFont("Arial", (int)(BASE_HOV_TEXT_SIZE * fontScale), FW_BOLD);

    // 3. Запоминаем текущий масштаб
    currentFontScale = fontScale;
}

// Выводит текст в заданных экранных координатах
void drawText(GLuint fontBase, float x, float y, const char* text) {
    if (!text) return;
    glRasterPos2f(x, y);
    glListBase(fontBase);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
}

// ========== UI: КНОПКИ ==========

// Рисует одну кнопку (обычную или с подсветкой при наведении)
static void drawButton(const Button* btn, int index, int isHovered) {
    float scale = buttonScale[index];
    float newW = btn->width * scale;
    float newH = btn->height * scale;
    float offsetX = (btn->width - newW) / 2.0f;
    float offsetY = (btn->height - newH) / 2.0f;

    GLuint currentTex = isHovered ? uiButtonHoverTex : uiButtonTex;

    // Фон (текстура)
    if (currentTex != 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentTex);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);   // возвращаем полную яркость

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(btn->x + offsetX, btn->y + offsetY);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(btn->x + offsetX + newW, btn->y + offsetY);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(btn->x + offsetX + newW, btn->y + offsetY + newH);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(btn->x + offsetX, btn->y + offsetY + newH);
        glEnd();
        glDisable(GL_TEXTURE_2D);
    } else {
        // Запасной вариант – тёмный прямоугольник
        glColor3f(0.18f, 0.18f, 0.18f);
        glBegin(GL_QUADS);
        glVertex2f(btn->x + offsetX, btn->y + offsetY);
        glVertex2f(btn->x + offsetX + newW, btn->y + offsetY);
        glVertex2f(btn->x + offsetX + newW, btn->y + offsetY + newH);
        glVertex2f(btn->x + offsetX, btn->y + offsetY + newH);
        glEnd();
    }

    // Текст (разная ширина букв для первой кнопки)
    GLuint currentFont = (isHovered) ? fontBaseHov : fontBase;
    float charWidth = 14.5f;
    if (index == 0) charWidth = 12.5f;

    charWidth = (isHovered) ? charWidth * 1.3f : charWidth;

    float currentTextWidth = strlen(btn->text) * charWidth;

    float textX = btn->x + offsetX + (newW - currentTextWidth) / 2.0f;
    float textY = btn->y + offsetY + (newH / 2.0f) + 11.0f;

    if (isHovered) glColor3f(1.0f, 0.92f, 0.70f);
    else glColor3f(0.95f, 0.95f, 0.95f);
    drawText(currentFont, textX, textY, btn->text);
}

// Обновляет анимацию масштабирования кнопок при наведении
static void updateButtons(void) {
    int btns = 0;
    Button* currentArray = buttons;

    if (currentState == STATE_MENU) {
        btns = 5;
    } 
    else if (currentState == STATE_LEVEL_SELECT) {
        btns = 4;
        currentArray = levelButtons;
    }
    else if (currentState == STATE_SIMULATION && isEndgame) {
        btns = 2;
        currentArray = endgameButtons;
    }
    for (int i = 0; i < btns; i++) {
        int hovered = (mouseX > currentArray[i].x && mouseX < currentArray[i].x + currentArray[i].width &&
            mouseY > currentArray[i].y && mouseY < currentArray[i].y + currentArray[i].height);
        if (hovered) {
            buttonScale[i] += 0.09f;
            if (buttonScale[i] > 1.16f) buttonScale[i] = 1.16f;
        }
        else {
            buttonScale[i] -= 0.085f;
            if (buttonScale[i] < 1.0f) buttonScale[i] = 1.0f;
        }
    }
}

// ========== ОТЛАДОЧНАЯ СЕТКА ==========

// Рисует серую сетку с шагом 40 пикселей
static void drawDebugGrid(void) {
    glColor3f(0.2f, 0.2f, 0.2f);
    glBegin(GL_LINES);
    for (int x = 0; x <= 1280; x += GRID_SIZE) {
        glVertex2f((float)x, 0.0f);
        glVertex2f((float)x, 720.0f);
    }
    for (int y = 0; y <= 720; y += GRID_SIZE) {
        glVertex2f(0.0f, (float)y);
        glVertex2f(1280.0f, (float)y);
    }
    glEnd();
}

// ========== ОТРИСОВКА КАРТЫ ==========

// Рисует закрашенный круг (для светофоров)
static void drawFilledCircle(float cx, float cy, float radius) {
    enum { SEGMENTS = 30 };
    static float unitX[SEGMENTS + 1];
    static float unitY[SEGMENTS + 1];
    static bool pointsReady = false;

    // Один раз рассчитываем вершины окружности радиусом 1.
    if (!pointsReady) {
        for (int i = 0; i <= SEGMENTS; i++) {
            float angle = 2.0f * 3.1415926f * (float)i / (float)SEGMENTS;
            unitX[i] = cosf(angle);
            unitY[i] = sinf(angle);
        }
        pointsReady = true;
    }

    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);

    // Масштабируем готовые координаты и сдвигаем круг в центр светофора.
    for (int i = 0; i <= SEGMENTS; i++) {
        glVertex2f(cx + radius * unitX[i], cy + radius * unitY[i]);
    }
    glEnd();
}

// Рисует одну клетку карты (трава, дорога, перекрёсток, светофор, спавнер)
static void drawTile(int x, int y, int type) {
    float fx = (float)GX(x);
    float fy = (float)GY(y);

    int offset = (currentLevel == 0) ? 1 : 0;

    if (type == TILE_HOUSE || type == TILE_HOUSE_BROWN || type == TILE_HOUSE_BLACK || type == TILE_HOUSE_BLACK2
        || type == TILE_TREE || type == TILE_TREE_ORANGE || type == TILE_TREE_GREEN || type == TILE_TREE_RED || type == TILE_TREE_BLACKGREEN
        || type == TILE_BUSH_HOR || type == TILE_BUSH_VER || type == TILE_BUSH_VERRIGHT || type == TILE_BUSH_LEFTUP || type == TILE_BUSH_RIGHTUP || type == TILE_BUSH_RIGHTDOWN) {
        
        GLuint currentTex;
        float multiplier;

        switch (type) {
        case TILE_HOUSE:
            currentTex = houseTex;
            multiplier = 11.8f;
            break;
        case TILE_HOUSE_BROWN:
            multiplier = 10.0f;
            currentTex = houseBrownTex;
            break;
        case TILE_HOUSE_BLACK:
            currentTex = houseBlackTex;
            multiplier = 12.0f;
            break;
        case TILE_HOUSE_BLACK2:
            currentTex = houseBlack2Tex;
            multiplier = 13.0f;
            break;
        case TILE_TREE:
            currentTex = treeTex;
            multiplier = 3.0f;
            break;
        case TILE_TREE_ORANGE:
            currentTex = treeOrangeTex;
            multiplier = 4.5f;
            break;
        case TILE_TREE_GREEN:
            currentTex = treeGreenTex;
            multiplier = 4.5f;
            break;
        case TILE_TREE_RED:
            currentTex = treeRedTex;
            multiplier = 4.0f;
            break;
        case TILE_TREE_BLACKGREEN:
            currentTex = treeBlackgreenTex;
            multiplier = 4.0f;
            break;
        case TILE_BUSH_HOR:
            currentTex = bushHorTex;
            multiplier = 1.05f;
            break;
        case TILE_BUSH_VER:
            currentTex = bushVerTex;
            multiplier = 1.05f;
            break;
        case TILE_BUSH_VERRIGHT:
            currentTex = bushVerrightTex;
            multiplier = 1.05f;
            break;
        case TILE_BUSH_LEFTUP:
            currentTex = bushLeftupTex;
            multiplier = 1.05f;
            break;
        case TILE_BUSH_RIGHTUP:
            currentTex = bushRightupTex;
            multiplier = 1.05f;
            break;
        case TILE_BUSH_RIGHTDOWN:
            currentTex = bushRightdownTex;
            multiplier = 1.05f;
            break;
        default:
            currentTex = houseTex;
            multiplier = 1.0f;
            break;
        }

        float drawSize = GRID_SIZE * multiplier;
        float hOffset = (drawSize - GRID_SIZE) / 2.0f;
        float vOffset = (drawSize - GRID_SIZE) / 2.0f;

        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, currentTex);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

        glBegin(GL_QUADS);
        // Левый верхний угол (отступаем вверх и влево)
        glTexCoord2f(0.0f, 0.0f);
        glVertex2f(fx - hOffset, fy - vOffset);

        // Правый верхний угол (отступаем вверх и вправо)
        glTexCoord2f(1.0f, 0.0f);
        glVertex2f(fx + GRID_SIZE + hOffset, fy - vOffset);

        // Правый нижний угол (отступаем вниз и вправо)
        glTexCoord2f(1.0f, 1.0f);
        glVertex2f(fx + GRID_SIZE + hOffset, fy + GRID_SIZE + vOffset);

        // Левый нижний угол (отступаем вниз и влево)
        glTexCoord2f(0.0f, 1.0f);
        glVertex2f(fx - hOffset, fy + GRID_SIZE + vOffset);
        glEnd();

        glDisable(GL_TEXTURE_2D);

        return;
    }

    // отрисовка
    switch (type) {
    case TILE_GRASS:                   glColor3f(0.28f, 0.46f, 0.28f); break;
    case TILE_ROAD_RIGHT:
    case TILE_ROAD_LEFT:
    case TILE_ROAD_UP:
    case TILE_ROAD_DOWN:
    case TILE_SPAWN:
    case TILE_INTERSECT:               glColor3f(0.2f, 0.2f, 0.2f); break;
    case TILE_TRAFFIC_LIGHT_GREEN:     glColor3f(0.3f, 0.4f, 0.3f); break;
    case TILE_TRAFFIC_LIGHT_YELLOW:    glColor3f(0.4f, 0.4f, 0.2f); break;
    case TILE_TRAFFIC_LIGHT_RED:       glColor3f(0.4f, 0.3f, 0.3f); break;
    case TILE_SIDEWALK:                glColor3f(0.55f, 0.55f, 0.55f); break;
    default:                           glColor3f(0.0f, 0.0f, 0.0f);
    }

    glBegin(GL_QUADS);
    glVertex2f(fx + offset, fy + offset);
    glVertex2f(fx + GRID_SIZE - offset, fy + offset);
    glVertex2f(fx + GRID_SIZE - offset, fy + GRID_SIZE - offset);
    glVertex2f(fx + offset, fy + GRID_SIZE - offset);
    glEnd();

    // Отрисовка разметки

    // Настраиваем толщину и цвет линий
    glLineWidth(2.0f);
    glColor3f(1.0f, 1.0f, 1.0f); // Белый цвет разметки

    // 1. Горизонтальные дороги (проверяем клетку СНИЗУ)
    if (type == TILE_ROAD_RIGHT || type == TILE_ROAD_LEFT || type == TILE_SPAWN || (type >= 5 && type <= 7) || type == TILE_INTERSECT) {
        if (y + 1 < MAP_HEIGHT) {
            int tileBelow = gameMap[y + 1][x];
            if (tileBelow == TILE_ROAD_RIGHT || tileBelow == TILE_ROAD_LEFT || tileBelow == TILE_SPAWN || ((tileBelow >= 5 && tileBelow <= 7) && type != TILE_INTERSECT)) {

                if (type != tileBelow) {
                    glBegin(GL_LINES);
                    glVertex2f(fx, fy + GRID_SIZE);
                    glVertex2f(fx + GRID_SIZE, fy + GRID_SIZE);
                    glEnd();
                }

            }
        }
    }

    // 2. Вертикальные дороги (проверяем клетку СПРАВА)
    if (type == TILE_ROAD_UP || type == TILE_ROAD_DOWN || type == TILE_SPAWN || (type >= 5 && type <= 7) || type == TILE_INTERSECT) {
        if (x + 1 < MAP_WIDTH) {
            int tileRight = gameMap[y][x + 1];
            if (tileRight == TILE_ROAD_UP || tileRight == TILE_ROAD_DOWN || tileRight == TILE_SPAWN || ((tileRight >= 5 && tileRight <= 7) && type != TILE_INTERSECT)) {

                if (type != tileRight) {
                    glBegin(GL_LINES);
                    glVertex2f(fx + GRID_SIZE, fy);
                    glVertex2f(fx + GRID_SIZE, fy + GRID_SIZE);
                    glEnd();
                }

            }
        }
    }

    if (isPauseMode) {
        // Стрелки направления на дорогах
        glColor3f(0.5f, 0.5f, 0.5f);
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        if (type == TILE_ROAD_RIGHT) {
            glVertex2f(fx + 10, fy + 20); glVertex2f(fx + 30, fy + 20);
            glVertex2f(fx + 30, fy + 20); glVertex2f(fx + 25, fy + 15);
            glVertex2f(fx + 30, fy + 20); glVertex2f(fx + 25, fy + 25);
        }
        else if (type == TILE_ROAD_LEFT) {
            glVertex2f(fx + 30, fy + 20); glVertex2f(fx + 10, fy + 20);
            glVertex2f(fx + 10, fy + 20); glVertex2f(fx + 15, fy + 15);
            glVertex2f(fx + 10, fy + 20); glVertex2f(fx + 15, fy + 25);
        }
        else if (type == TILE_ROAD_UP) {
            glVertex2f(fx + 20, fy + 30); glVertex2f(fx + 20, fy + 10);
            glVertex2f(fx + 20, fy + 10); glVertex2f(fx + 15, fy + 15);
            glVertex2f(fx + 20, fy + 10); glVertex2f(fx + 25, fy + 15);
        }
        else if (type == TILE_ROAD_DOWN) {
            glVertex2f(fx + 20, fy + 10); glVertex2f(fx + 20, fy + 30);
            glVertex2f(fx + 20, fy + 30); glVertex2f(fx + 15, fy + 25);
            glVertex2f(fx + 20, fy + 30); glVertex2f(fx + 25, fy + 25);
        }
        else if (type == TILE_INTERSECT) {
            glVertex2f(fx + 15, fy + 20); glVertex2f(fx + 25, fy + 20);
            glVertex2f(fx + 20, fy + 15); glVertex2f(fx + 20, fy + 25);
        }
        glEnd();

        // Рамка спавнера
        if (type == TILE_SPAWN) {
            glColor3f(0.0f, 1.0f, 0.5f);
            glBegin(GL_LINE_LOOP);
            glVertex2f(fx + 5, fy + 5); glVertex2f(fx + 35, fy + 5);
            glVertex2f(fx + 35, fy + 35); glVertex2f(fx + 5, fy + 35);
            glEnd();
        }
    }

    // Светофор (зелёный / жёлтый / красный круг с ободком)
    if (type == TILE_TRAFFIC_LIGHT_GREEN || type == TILE_TRAFFIC_LIGHT_YELLOW || type == TILE_TRAFFIC_LIGHT_RED) {
        float centerX = fx + 20.0f;
        float centerY = fy + 20.0f;
        float lightRadius = 10.0f;
        float rimRadius = lightRadius + 1.5f;

        glColor3f(0.0f, 0.0f, 0.0f);
        drawFilledCircle(centerX, centerY, rimRadius);

        if (type == TILE_TRAFFIC_LIGHT_GREEN)       glColor3f(0.0f, 1.0f, 0.0f);
        else if (type == TILE_TRAFFIC_LIGHT_YELLOW) glColor3f(1.0f, 1.0f, 0.0f);
        else     glColor3f(1.0f, 0.0f, 0.0f);

        drawFilledCircle(centerX, centerY, lightRadius);
    }
}

// ========== ОТРИСОВКА МАШИН ==========

// Рисует машину с текстурой и поворотом в зависимости от направления
void drawVehicle(Vehicle* v) {
    if (!v) return;

    // Если машина взрывается, рисуем текстуру взрыва, иначе — обычную текстуру машины
    if (v->isExploding) {
        glBindTexture(GL_TEXTURE_2D, boomTex);
    }
    else {
        glBindTexture(GL_TEXTURE_2D, v->texID);
    }

    glPushMatrix();
    glTranslatef(v->x, v->y, 0.0f);

    float angle = 0.0f;
    if (v->dirX == 1)  angle = 0.0f;
    if (v->dirX == -1) angle = 180.0f;
    if (v->dirY == 1)  angle = 90.0f;
    if (v->dirY == -1) angle = -90.0f;

    glRotatef(angle - 90.0f, 0.0f, 0.0f, 1.0f);

    glEnable(GL_TEXTURE_2D);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    float length = 55.0f;
    float width = 55.0f;

    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(-length / 2, -width / 2);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(length / 2, -width / 2);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(length / 2, width / 2);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(-length / 2, width / 2);
    glEnd();

    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
}

// ========== СВЕТОФОРЫ ==========

// Переключает жёлтый сигнал в зелёный или красный по истечении YELLOW_DURATION
void updateTrafficLights(float dt) {
    int count;
    const MapCell* cells = getLightCells(&count);

    for (int i = 0; i < count; i++) {
        int x = cells[i].x;
        int y = cells[i].y;

        // Список хранит координаты. Текущий цвет смотрим на карте.
        if (gameMap[y][x] == TILE_TRAFFIC_LIGHT_YELLOW) {
            trafficLightTimer[y][x] -= dt;

            if (trafficLightTimer[y][x] <= 0.0f) {
                if (yellowToGreen[y][x]) {
                    gameMap[y][x] = TILE_TRAFFIC_LIGHT_GREEN;
                }
                else {
                    gameMap[y][x] = TILE_TRAFFIC_LIGHT_RED;
                }

                trafficLightTimer[y][x] = 0.0f;
                yellowToGreen[y][x] = false;
            }
        }
    }
}

// ========== ОКНА ПОБЕДЫ И ПОРАЖЕНИЯ ==========

void drawEndGameOverlay(const char* title, bool isVictory) {
    // Фоновая клякса
    if (endgameBgTex != 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, endgameBgTex);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

        // Растягиваем на всё окно
        float bgX = GX(6.5);
        float bgY = GY(2);
        float bgW = GX(19);
        float bgH = GY(12.5);

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(bgX, bgY);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(bgX + bgW, bgY);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(bgX + bgW, bgY + bgH);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(bgX, bgY + bgH);
        glEnd();

        glDisable(GL_TEXTURE_2D);
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    // Кнопки
    for (int i = 0; i < 2; i++) {
        int hovered = (mouseX > endgameButtons[i].x && mouseX < endgameButtons[i].x + endgameButtons[i].width &&
            mouseY > endgameButtons[i].y && mouseY < endgameButtons[i].y + endgameButtons[i].height);
        drawButton(&endgameButtons[i], i, hovered);
    }

    // 3. Заголовок
    if (isVictory) {
        glColor3f(0.0f, 1.0f, 0.0f); // Зеленый для победы
        drawText(fontBase, GX(13), GY(6.5), title);
    }
    else {
        glColor3f(1.0f, 0.0f, 0.0f); // Красный для поражения
        drawText(fontBase, GX(14.9), GY(6.5), title);
    }

    // 4. Дополнительная информация (для победы)
    if (isVictory) {
        char timeBuf[32];
        int mins = (int)gameTimer / 60;
        int secs = (int)gameTimer % 60;
        sprintf(timeBuf, "Time spent: %02d:%02d", mins, secs);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(fontBase, GX(13.5), GY(7.5), timeBuf);
    }
}

// Функции-обертки для вызова в главном render()
void drawVictoryScreen() { drawEndGameOverlay("LEVEL COMPLETED", true); }
void drawDefeatScreen() { drawEndGameOverlay("FAILED", false); }

// Установка разрешения
void setup_projection() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    glOrtho(0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, 0, -1, 1);

    glMatrixMode(GL_MODELVIEW);
}

// ========== ГЛАВНЫЙ РЕНДЕР ==========

void render(void) {
    setup_projection();

    glClearColor(0.08f, 0.15f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDisable(GL_TEXTURE_2D);

    updateButtons();

    if (currentState == STATE_MENU) {
        // Фоновая клякса
        if (titlePlateTex != 0) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, titlePlateTex);
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

            float pX = GX(1.0f);
            float pY = GY(-2.5f);
            float pW = GX(30.0f);
            float pH = GY(15.0f);

            glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 0.0f); glVertex2f(pX, pY);
            glTexCoord2f(1.0f, 0.0f); glVertex2f(pX + pW, pY);
            glTexCoord2f(1.0f, 1.0f); glVertex2f(pX + pW, pY + pH);
            glTexCoord2f(0.0f, 1.0f); glVertex2f(pX, pY + pH);
            glEnd();

            glDisable(GL_TEXTURE_2D);
        }

        // Заголовок текстом
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(fontBaseTitle, GX(5.6f), GY(6.2f), "TRAFFIC SIMULATOR");

        // Кнопки меню
        for (int i = 0; i < 5; i++) {
            int hovered = (mouseX > buttons[i].x && mouseX < buttons[i].x + buttons[i].width &&
                           mouseY > buttons[i].y && mouseY < buttons[i].y + buttons[i].height);
            drawButton(&buttons[i], i, hovered);
        }
    } else if (currentState == STATE_LEVEL_SELECT) {
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(fontBaseTitle, GX(2.8f), GY(3), "SELECT DIFFICULTY LEVEL");
        for (int i = 0; i < 4; i++) {
            int hovered = (mouseX > levelButtons[i].x && mouseX < levelButtons[i].x + levelButtons[i].width &&
                           mouseY > levelButtons[i].y && mouseY < levelButtons[i].y + levelButtons[i].height);
            drawButton(&levelButtons[i], i, hovered);
        }
    } else if (currentState == STATE_SIMULATION) {
        // Карта
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                int tile = gameMap[y][x];
                if (tile == TILE_HOUSE || tile == TILE_HOUSE_BROWN  || tile == TILE_HOUSE_BLACK || tile == TILE_HOUSE_BLACK2
                    || tile == TILE_TREE || tile == TILE_TREE_ORANGE || tile == TILE_TREE_GREEN || tile == TILE_TREE_RED || tile == TILE_TREE_BLACKGREEN
                    || tile == TILE_BUSH_HOR || tile == TILE_BUSH_VER || tile == TILE_BUSH_VERRIGHT || tile == TILE_BUSH_LEFTUP || tile == TILE_BUSH_RIGHTUP || tile == TILE_BUSH_RIGHTDOWN) {
                    drawTile(x, y, TILE_GRASS);
                }
                else {
                    drawTile(x, y, tile);
                }
            }
        }

        // Машины
        Vehicle* currV = vehicleList;
        while (currV != NULL) {
            drawVehicle(currV);
            currV = currV->next;
        }
        
        // кусты
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                int tile = gameMap[y][x];
                if (tile == TILE_BUSH_HOR || tile == TILE_BUSH_VER || tile == TILE_BUSH_VERRIGHT || tile == TILE_BUSH_LEFTUP || tile == TILE_BUSH_RIGHTUP || tile == TILE_BUSH_RIGHTDOWN) {
                    drawTile(x, y, tile);
                }
            }
        }

        // Тeкстурки
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                int tile = gameMap[y][x];
                if (tile == TILE_HOUSE || tile == TILE_HOUSE_BROWN || tile == TILE_HOUSE_BLACK || tile == TILE_HOUSE_BLACK2
                    || tile == TILE_TREE || tile == TILE_TREE_ORANGE || tile == TILE_TREE_GREEN || tile == TILE_TREE_RED || tile == TILE_TREE_BLACKGREEN) {
                    drawTile(x, y, tile);
                }
            }
        }

        // HUD
        if (isPauseMode) {
            glColor3f(1.0f, 0.5f, 0.0f);
            if (currentLevel == 0) {
                drawText(fontBase, 30, 30, "MODE: MAP EDITOR");
            }
            else {
                drawText(fontBase, 30, 30, "MODE: PAUSE");
            }
            glColor3f(1.0f, 1.0f, 1.0f);
            drawText(fontBase, 30, 70, "PRESS [SPACE] TO START SIMULATION");
        } else {
            glColor3f(0.0f, 1.0f, 0.0f);
            drawText(fontBase, 30, 30, "MODE: SIMULATION");
            glColor3f(1.0f, 1.0f, 1.0f);
            drawText(fontBase, 30, 70, "CLICK TRAFFIC LIGHTS TO TOGGLE");
        }

        char levelText[50];
        sprintf(levelText, "CURRENT LEVEL: %d", currentLevel);
        drawText(fontBase, 30, 110, levelText);

        if (currentLevel == 0) {
            // Текущая кисть редактора
            char brushText[30];
            const char* typeName = "Unknown";

            switch (currentBrush) {
            case TILE_ROAD_RIGHT: typeName = "Road Right >"; break;
            case TILE_ROAD_LEFT:  typeName = "Road Left <"; break;
            case TILE_ROAD_UP:    typeName = "Road Up /\\"; break;
            case TILE_ROAD_DOWN:  typeName = "Road Down \\/"; break;
            case TILE_TRAFFIC_LIGHT_GREEN: typeName = "Traffic Light"; break;
            case TILE_INTERSECT:  typeName = "Intersection"; break;
            case TILE_SPAWN:      typeName = "Spawner"; break;
            }
            sprintf(brushText, "BRUSH: %s", typeName);
            glColor3f(1.0f, 1.0f, 1.0f);
            drawText(fontBase, 30, 150, brushText);
        }
        else {
            glColor3f(1.0f, 1.0f, 1.0f);
            // Таймер
            char timerText[32];
            int minutes = (int)gameTimer / 60;
            int seconds = (int)gameTimer % 60;

            sprintf(timerText, "TIME: %02d:%02d", minutes, seconds);
            drawText(fontBase, 1015, 30, timerText);

            // Счетчик проехавших машин
            char statsText[32];
            int targetCars;
            if (currentLevel == 1) targetCars = 20;
            else if (currentLevel == 2) targetCars = 30;
            else if (currentLevel == 3) targetCars = 40;

            sprintf(statsText, "CARS PASSED: %d/%d", carsPassedCount, targetCars);
            drawText(fontBase, 1015, 60, statsText);

            // Счетчик жизней
            sprintf(statsText, "LIVES: %d", lives);
            drawText(fontBase, 1015, 90, statsText);
        }

        // Конец игры
        if (isEndgame) {
            if (lives > 0) drawVictoryScreen();
            else drawDefeatScreen();
        }
    }
    else if (currentState == STATE_HIGHSCORES) {
        // Фон
        if (helpBgTex != 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, helpBgTex);
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            float bgX = GX(-3), bgY = GY(-4), bgW = GX(38), bgH = GY(25);
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0); glVertex2f(bgX, bgY);
            glTexCoord2f(1, 0); glVertex2f(bgX + bgW, bgY);
            glTexCoord2f(1, 1); glVertex2f(bgX + bgW, bgY + bgH);
            glTexCoord2f(0, 1); glVertex2f(bgX, bgY + bgH);
            glEnd();
            glDisable(GL_TEXTURE_2D);
        }

        // Заголовок (таким же шрифтом, как "HOW TO PLAY")
        glColor3f(1.0f, 1.0f, 0.3f);
        drawText(fontBaseHov, GX(13), GY(2), "HIGH SCORES");

        const char* levelNames[] = { "EASY", "MEDIUM", "HARD" };
        // Колонки чуть правее
        float colX[3] = { GX(3.5), GX(14), GX(25) };
        float colY = GY(6);

        for (int level = 0; level < 3; level++) {
            // Заголовок уровня
            glColor3f(1.0f, 0.7f, 0.3f);
            drawText(fontBaseHov, colX[level], colY, levelNames[level]);

            // Рекорды
            glColor3f(0.9f, 0.9f, 0.9f);
            ScoreNode* curr = highScoresList[level];
            int place = 1;

            if (curr == NULL) {
                drawText(fontBase, colX[level], colY + GY(1.5f), "No records");
            }

            while (curr != NULL && place <= 3) {
                char scoreStr[64];
                int mins = (int)curr->time.timeSeconds / 60;
                int secs = (int)curr->time.timeSeconds % 60;
                sprintf(scoreStr, "%d. %02d:%02d", place, mins, secs);
                drawText(fontBase, colX[level], colY + GY(1.0f) * place, scoreStr);
                curr = curr->next;
                place++;
            }
        }
    }
    else if (currentState == STATE_HELP) {
        // Фоновая клякса
        if (helpBgTex != 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, helpBgTex);
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

            // Растягиваем на всё окно
            float bgX = GX(-3);
            float bgY = GY(-4);
            float bgW = GX(38);  // 1280px
            float bgH = GY(25);  // 720px

            glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 0.0f); glVertex2f(bgX, bgY);
            glTexCoord2f(1.0f, 0.0f); glVertex2f(bgX + bgW, bgY);
            glTexCoord2f(1.0f, 1.0f); glVertex2f(bgX + bgW, bgY + bgH);
            glTexCoord2f(0.0f, 1.0f); glVertex2f(bgX, bgY + bgH);
            glEnd();

            glDisable(GL_TEXTURE_2D);
            glDisable(GL_BLEND);
        }

        float startY = GY(4);
        float lineHeight = GY(1.2f);

        // Заголовок
        glColor3f(1.0f, 1.0f, 0.3f);
        drawText(fontBaseHov, GX(13), GY(2), "HOW TO PLAY");

        // Редактор
        glColor3f(1.0f, 0.7f, 0.3f);
        drawText(fontBaseHov, GX(4), startY, "EDITOR MODE:");

        glColor3f(0.9f, 0.9f, 0.9f);
        drawText(fontBase, GX(4), startY + lineHeight, "1-4 - Select road direction (right/left/up/down)");
        drawText(fontBase, GX(4), startY + lineHeight * 2, "5 - Select intersection tile");
        drawText(fontBase, GX(4), startY + lineHeight * 3, "6 - Select traffic light");
        drawText(fontBase, GX(4), startY + lineHeight * 4, "7 - Select spawn point");
        drawText(fontBase, GX(4), startY + lineHeight * 5, "LMB - Place selected tile");
        drawText(fontBase, GX(4), startY + lineHeight * 6, "RMB - Erase tile (place grass)");
        drawText(fontBase, GX(4), startY + lineHeight * 7, "SPACE - Switch to Simulation mode");
        drawText(fontBase, GX(4), startY + lineHeight * 8, "F8 - Toggle debug grid");

        // Симуляция
        float simY = GY(4);
        glColor3f(1.0f, 0.7f, 0.3f);
        drawText(fontBaseHov, GX(19), simY, "SIMULATION MODE:");

        glColor3f(0.9f, 0.9f, 0.9f);
        drawText(fontBase, GX(19), simY + lineHeight, "LMB on traffic light - Toggle signal");
        drawText(fontBase, GX(19), simY + lineHeight * 2, "SPACE - Switch to Editor mode");
        drawText(fontBase, GX(19), simY + lineHeight * 3, "F8 - Toggle debug grid");

        // Общее
        float generalY = simY + lineHeight * 5;
        glColor3f(1.0f, 0.7f, 0.3f);
        drawText(fontBaseHov, GX(19), generalY, "GENERAL:");

        glColor3f(0.9f, 0.9f, 0.9f);
        drawText(fontBase, GX(19), generalY + lineHeight, "ESC - Return to main menu");

        glDisable(GL_TEXTURE_2D);   // выключаем текстуру
        glEnable(GL_BLEND);         // включаем блендинг обратно (если был выключен)
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);  // сбрасываем цвет
    }

    if (showDebugGrid) drawDebugGrid();
}