#pragma comment(linker, "/subsystem:windows /entry:WinMainCRTStartup")
#include <windows.h>
#include <vector>
#include <time.h>

#define SCREEN_WIDTH 10
#define SCREEN_HEIGHT 20
#define BLOCK_SIZE 30

int blocks[7][4][4] = {
    {{1,1,1,1},{0,0,0,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,1,0},{1,0,0,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,1,0},{0,0,1,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,1,0},{0,1,0,0},{0,0,0,0},{0,0,0,0}}
};

int field[SCREEN_HEIGHT][SCREEN_WIDTH] = { 0 };
int flashLine[SCREEN_HEIGHT] = { 0 };
int curX, curY, curType, curBlock[4][4];
int targetX, targetRotCount;
bool isGameOver = false;
RECT btnRect = { 60, 260, 240, 340 };
time_t startTime = 0;
time_t endTime = 0;

bool CheckCollision(int nx, int ny, int targetBlock[4][4]) {
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
        if (targetBlock[y][x]) {
            int fx = nx + x, fy = ny + y;
            if (fx < 0 || fx >= SCREEN_WIDTH || fy >= SCREEN_HEIGHT || (fy >= 0 && field[fy][fx])) return true;
        }
    }
    return false;
}

void Think() {
    // 評価の重み（調整のキモ）
    const int WEIGHT_LINE_CLEAR = 500;   // 行消去（少し下げる）
    const int WEIGHT_HOLES = -4000; // 穴（大幅にペナルティ増）
    const int WEIGHT_BUMPINESS = -100;  // 凹凸（ペナルティ増）
    const int WEIGHT_AGGREGATE_HEIGHT = -15;   // 合計の高さ（少し重く）
    const int WEIGHT_LANDING_HEIGHT = 10;    // 接地位置の低さ（より下へ）

    int bestScore = -9999999;
    targetX = 3;
    targetRotCount = 0;

    for (int r = 0; r < 4; r++) {
        int testBlock[4][4];
        if (r == 0) memcpy(testBlock, blocks[curType], sizeof(testBlock));
        else {
            int prev[4][4]; memcpy(prev, testBlock, sizeof(testBlock));
            for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) testBlock[x][3 - y] = prev[y][x];
        }

        for (int tx = -3; tx < SCREEN_WIDTH; tx++) {
            if (CheckCollision(tx, 0, testBlock)) continue;

            int ty = 0;
            while (!CheckCollision(tx, ty + 1, testBlock)) ty++;

            // シミュレーション用の仮想フィールド
            int tempField[SCREEN_HEIGHT][SCREEN_WIDTH];
            memcpy(tempField, field, sizeof(tempField));
            for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++)
                if (testBlock[y][x]) tempField[ty + y][tx + x] = 1;

            // --- 特徴量の抽出 ---
            int linesCleared = 0;
            for (int y = 0; y < SCREEN_HEIGHT; y++) {
                bool full = true;
                for (int x = 0; x < SCREEN_WIDTH; x++) if (!tempField[y][x]) full = false;
                if (full) linesCleared++;
            }

            int holes = 0;
            int aggregateHeight = 0;
            int heights[SCREEN_WIDTH] = { 0 };
            for (int x = 0; x < SCREEN_WIDTH; x++) {
                bool blockFound = false;
                for (int y = 0; y < SCREEN_HEIGHT; y++) {
                    if (tempField[y][x]) {
                        if (!blockFound) {
                            heights[x] = SCREEN_HEIGHT - y;
                            aggregateHeight += heights[x];
                            blockFound = true;
                        }
                    }
                    else if (blockFound) {
                        holes++; // 上にブロックがあるのに空いているマス
                    }
                }
            }

            int bumpiness = 0;
            for (int x = 0; x < SCREEN_WIDTH - 1; x++) {
                int diff = heights[x] - heights[x + 1];
                bumpiness += (diff > 0) ? diff : -diff;
            }

            // --- 評価スコアの計算 ---
            int score = (linesCleared * WEIGHT_LINE_CLEAR)
                + (holes * WEIGHT_HOLES)
                + (bumpiness * WEIGHT_BUMPINESS)
                + (aggregateHeight * WEIGHT_AGGREGATE_HEIGHT)
                + (ty * WEIGHT_LANDING_HEIGHT);

            if (score > bestScore) {
                bestScore = score;
                targetX = tx;
                targetRotCount = r;
            }
        }
    }
}

void Spawn() {
    curX = 3; curY = 0;
    curType = rand() % 7;
    memcpy(curBlock, blocks[curType], sizeof(curBlock));
    Think();
}

void Draw(HDC hdc) {
    HBRUSH bgBrush = CreateSolidBrush(RGB(10, 10, 20));
    RECT clientRect; GetClientRect(WindowFromDC(hdc), &clientRect);
    FillRect(hdc, &clientRect, bgBrush); DeleteObject(bgBrush);
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            COLORREF color = field[y][x] ? RGB(0, 200, 255) : RGB(30, 30, 40);
            if (flashLine[y] > 0) color = RGB(255, 255, 255);
            HBRUSH br = CreateSolidBrush(color);
            RECT r = { x * BLOCK_SIZE + 1, y * BLOCK_SIZE + 1, (x + 1) * BLOCK_SIZE - 1, (y + 1) * BLOCK_SIZE - 1 };
            FillRect(hdc, &r, br); DeleteObject(br);
        }
        if (flashLine[y] > 0) flashLine[y]--;
    }
    int ghostY = curY;
    while (!CheckCollision(curX, ghostY + 1, curBlock)) ghostY++;
    HPEN ghostPen = CreatePen(PS_DOT, 1, RGB(100, 100, 100));
    SelectObject(hdc, ghostPen); SelectObject(hdc, GetStockObject(NULL_BRUSH));
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (curBlock[y][x])
        Rectangle(hdc, (curX + x) * BLOCK_SIZE + 5, (ghostY + y) * BLOCK_SIZE + 5, (curX + x + 1) * BLOCK_SIZE - 5, (ghostY + y + 1) * BLOCK_SIZE - 5);
    DeleteObject(ghostPen);
    HBRUSH curBrush = CreateSolidBrush(RGB(255, 150, 0));
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (curBlock[y][x]) {
        RECT r = { (curX + x) * BLOCK_SIZE + 1, (curY + y) * BLOCK_SIZE + 1, (curX + x + 1) * BLOCK_SIZE - 1, (curY + y + 1) * BLOCK_SIZE - 1 };
        FillRect(hdc, &r, curBrush);
    }
    DeleteObject(curBrush);

    if (isGameOver) {
        SetBkMode(hdc, TRANSPARENT);

        // --- ボタン描画 (案2 角丸 + 案3 グロス質感) ---
        // 1. 土台の青い角丸
        HBRUSH hBaseBr = CreateSolidBrush(RGB(30, 100, 220));
        HPEN hNeonPen = CreatePen(PS_SOLID, 2, RGB(0, 255, 255));
        HGDIOBJ hOldBr = SelectObject(hdc, hBaseBr);
        HGDIOBJ hOldPen = SelectObject(hdc, hNeonPen);
        RoundRect(hdc, btnRect.left, btnRect.top, btnRect.right, btnRect.bottom, 20, 20);

        // 2. 光沢エフェクト (上半分を少し明るくしてガラス感を出す)
        HBRUSH hLightBr = CreateSolidBrush(RGB(80, 150, 255));
        RECT lightRect = { btnRect.left + 3, btnRect.top + 3, btnRect.right - 3, btnRect.top + (btnRect.bottom - btnRect.top) / 2 };
        // 角丸の中央付近だけ塗る
        SelectObject(hdc, GetStockObject(NULL_PEN));
        SelectObject(hdc, hLightBr);
        RoundRect(hdc, lightRect.left, lightRect.top, lightRect.right, lightRect.bottom, 15, 15);

        DeleteObject(hBaseBr);
        DeleteObject(hNeonPen);
        DeleteObject(hLightBr);

        // --- 文字の描画 ---
        SetTextColor(hdc, RGB(255, 255, 255));
        HFONT hFontBtn = CreateFont(24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial");
        SelectObject(hdc, hFontBtn);
        RECT txtRect = btnRect; txtRect.bottom -= 30;
        DrawText(hdc, L"RESTART", -1, &txtRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        int elapsed = (int)difftime(endTime, startTime);
        wchar_t timeText[32];
        wsprintf(timeText, L"Time %d:%02d", elapsed / 60, elapsed % 60);
        HFONT hFontTime = CreateFont(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial");
        SelectObject(hdc, hFontTime);
        RECT timeRect = btnRect; timeRect.top += 35;
        DrawText(hdc, timeText, -1, &timeRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, hOldBr);
        SelectObject(hdc, hOldPen);
        DeleteObject(hFontBtn);
        DeleteObject(hFontTime);
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static int rotDelay = 0;
    switch (uMsg) {
    case WM_CREATE:
        srand((unsigned int)time(NULL));
        startTime = time(NULL);
        Spawn();
        SetTimer(hwnd, 1, 150, NULL);
        return 0;
    case WM_LBUTTONDOWN:
        if (isGameOver) {
            int mx = LOWORD(lParam), my = HIWORD(lParam);
            if (mx >= btnRect.left && mx <= btnRect.right && my >= btnRect.top && my <= btnRect.bottom) {
                memset(field, 0, sizeof(field));
                isGameOver = false; startTime = time(NULL); Spawn();
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        return 0;
    case WM_TIMER:
        if (isGameOver) return 0;
        for (int i = 0; i < SCREEN_HEIGHT; i++) if (flashLine[i] == 1) {
            for (int ty = i; ty > 0; ty--) for (int tx = 0; tx < SCREEN_WIDTH; tx++) field[ty][tx] = field[ty - 1][tx];
            for (int tx = 0; tx < SCREEN_WIDTH; tx++) field[0][tx] = 0;
            flashLine[i] = 0;
        }
        if (targetRotCount > 0 && curY >= 2) {
            rotDelay++;
            if (rotDelay >= 5) {
                int next[4][4];
                for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) next[x][3 - y] = curBlock[y][x];
                if (!CheckCollision(curX, curY, next)) { memcpy(curBlock, next, sizeof(curBlock)); targetRotCount--; }
                else targetRotCount = 0;
                rotDelay = 0;
            }
        }
        if (curX < targetX && !CheckCollision(curX + 1, curY, curBlock)) curX++;
        else if (curX > targetX && !CheckCollision(curX - 1, curY, curBlock)) curX--;
        if (!CheckCollision(curX, curY + 1, curBlock)) curY++;
        else {
            for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (curBlock[y][x]) field[curY + y][curX + x] = 1;
            for (int y = 0; y < SCREEN_HEIGHT; y++) {
                bool full = true;
                for (int x = 0; x < SCREEN_WIDTH; x++) if (!field[y][x]) full = false;
                if (full) flashLine[y] = 5;
            }
            Spawn();
            if (CheckCollision(curX, curY, curBlock)) { isGameOver = true; endTime = time(NULL); }
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_PAINT: { PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); Draw(hdc); EndPaint(hwnd, &ps); return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    const wchar_t CLASS_NAME[] = L"AI_TETRIS_STYLISH";
    WNDCLASS wc = { 0 }; wc.lpfnWndProc = WindowProc; wc.hInstance = hInst; wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); RegisterClass(&wc);

    // 指定された座標とスタイルでウィンドウを作成
    HWND hwnd = CreateWindowEx(WS_EX_LAYERED, CLASS_NAME, L"AI Tetris", WS_OVERLAPPEDWINDOW, 10, 350,
        BLOCK_SIZE * SCREEN_WIDTH + 16, BLOCK_SIZE * SCREEN_HEIGHT + 39, NULL, NULL, hInst, NULL);

    SetLayeredWindowAttributes(hwnd, 0, 220, LWA_ALPHA);
    ShowWindow(hwnd, nShow);
    MSG msg; while (GetMessage(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    return 0;
}