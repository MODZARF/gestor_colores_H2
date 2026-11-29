#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define WINDOW_WIDTH 620
#define WINDOW_HEIGHT 440
#define MAX_COLORS 15
#define HEX_LEN 8
#define MAX_HEX_TOTAL (MAX_COLORS * HEX_LEN)

#define ID_BTN_COLOR_BASE 1000
#define ID_EDIT_HEX 2001
#define ID_BTN_COPY 2002
#define ID_BTN_PASTE 2003

typedef struct {
    char hexRaw[HEX_LEN + 1]; /* Formato en memoria: BBGGRRAA */
} ColorEntry;

typedef struct {
    HWND hwnd;
    HWND groupColors;
    HWND editHex;
    HWND btnCopy;
    HWND btnPaste;
    HWND colorButtons[MAX_COLORS];
    HBRUSH colorBrushes[MAX_COLORS];
    HFONT fontTitle;
    HFONT fontNormal;
    HFONT fontMono;
    COLORREF customColors[16];
    ColorEntry colores[MAX_COLORS];
    int colorCount;
} AppState;

static int HexByteToInt(const char *hex2) {
    char buf[3];
    buf[0] = hex2[0];
    buf[1] = hex2[1];
    buf[2] = '\0';
    return (int)strtol(buf, NULL, 16);
}

static void FormatBBGGRRAA(int b, int g, int r, const char *alphaHex, char *outBuf) {
    sprintf(outBuf, "%02X%02X%02X%c%c",
            b & 0xFF, g & 0xFF, r & 0xFF, alphaHex[0], alphaHex[1]);
}

static void ClearColorBrushes(AppState *state) {
    int i;
    for (i = 0; i < MAX_COLORS; ++i) {
        if (state->colorBrushes[i]) {
            DeleteObject(state->colorBrushes[i]);
            state->colorBrushes[i] = NULL;
        }
    }
}

static void ActualizarInterfaz(AppState *state) {
    char cadenaCompleta[MAX_HEX_TOTAL + 1];
    int i;

    ClearColorBrushes(state);
    cadenaCompleta[0] = '\0';

    for (i = 0; i < MAX_COLORS; ++i) {
        if (i < state->colorCount) {
            const char *hexRaw = state->colores[i].hexRaw;
            int b = HexByteToInt(hexRaw);
            int g = HexByteToInt(hexRaw + 2);
            int r = HexByteToInt(hexRaw + 4);

            strcat(cadenaCompleta, hexRaw);
            state->colorBrushes[i] = CreateSolidBrush(RGB(r, g, b));
            EnableWindow(state->colorButtons[i], TRUE);
        } else {
            EnableWindow(state->colorButtons[i], FALSE);
        }
        InvalidateRect(state->colorButtons[i], NULL, TRUE);
    }

    SetWindowTextA(state->editHex, cadenaCompleta);
}

static void SeleccionarNuevoColor(AppState *state, int idx) {
    const char *hexRaw;
    int bInit, gInit, rInit;
    char alphaOriginal[3];
    CHOOSECOLORA cc;

    if (idx < 0 || idx >= state->colorCount) {
        return;
    }

    hexRaw = state->colores[idx].hexRaw;
    bInit = HexByteToInt(hexRaw);
    gInit = HexByteToInt(hexRaw + 2);
    rInit = HexByteToInt(hexRaw + 4);
    alphaOriginal[0] = hexRaw[6];
    alphaOriginal[1] = hexRaw[7];
    alphaOriginal[2] = '\0';

    ZeroMemory(&cc, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = state->hwnd;
    cc.lpCustColors = state->customColors;
    cc.rgbResult = RGB(rInit, gInit, bInit);
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;

    if (ChooseColorA(&cc)) {
        int r = GetRValue(cc.rgbResult);
        int g = GetGValue(cc.rgbResult);
        int b = GetBValue(cc.rgbResult);

        FormatBBGGRRAA(b, g, r, alphaOriginal, state->colores[idx].hexRaw);
        ActualizarInterfaz(state);
    }
}

static BOOL GetClipboardTextA(HWND hwnd, char *outBuf, size_t maxLen) {
    BOOL ok = FALSE;
    if (!OpenClipboard(hwnd)) {
        return FALSE;
    }

    HANDLE hData = GetClipboardData(CF_TEXT);
    if (hData) {
        const char *pszText = (const char *)GlobalLock(hData);
        if (pszText) {
            strncpy(outBuf, pszText, maxLen - 1);
            outBuf[maxLen - 1] = '\0';
            GlobalUnlock(hData);
            ok = TRUE;
        }
    }

    CloseClipboard();
    return ok;
}

static BOOL SetClipboardTextA(HWND hwnd, const char *text) {
    size_t bytes;
    HGLOBAL hGlob;
    void *pDst;

    if (!OpenClipboard(hwnd)) {
        return FALSE;
    }

    EmptyClipboard();
    bytes = strlen(text) + 1;
    hGlob = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hGlob) {
        CloseClipboard();
        return FALSE;
    }

    pDst = GlobalLock(hGlob);
    if (pDst) {
        memcpy(pDst, text, bytes);
        GlobalUnlock(hGlob);
    }

    if (!SetClipboardData(CF_TEXT, hGlob)) {
        GlobalFree(hGlob);
        CloseClipboard();
        return FALSE;
    }

    CloseClipboard();
    return TRUE;
}

static void PegarHex(AppState *state) {
    char raw[4096];
    char limpio[MAX_HEX_TOTAL + 8];
    size_t lenLimpio = 0;
    size_t i;
    int totalColores;

    if (!GetClipboardTextA(state->hwnd, raw, sizeof(raw))) {
        MessageBoxA(state->hwnd, "El portapapeles está vacío o no contiene texto válido.", "Atención", MB_ICONWARNING);
        return;
    }

    for (i = 0; raw[i] != '\0'; ++i) {
        unsigned char ch = (unsigned char)raw[i];
        if (!isspace(ch)) {
            if (lenLimpio >= sizeof(limpio) - 1) {
                MessageBoxA(state->hwnd, "Máximo 15 colores permitidos.", "Límite excedido", MB_ICONERROR);
                return;
            }
            limpio[lenLimpio++] = (char)toupper(ch);
        }
    }
    limpio[lenLimpio] = '\0';

    if (lenLimpio == 0) {
        return;
    }

    for (i = 0; i < lenLimpio; ++i) {
        char ch = limpio[i];
        int esHex = ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F'));
        if (!esHex) {
            MessageBoxA(state->hwnd, "El texto contiene caracteres no hexadecimales válidos.", "Error de formato", MB_ICONERROR);
            return;
        }
    }

    if (lenLimpio % HEX_LEN != 0) {
        MessageBoxA(state->hwnd, "La longitud debe ser múltiplo de 8 caracteres (4 bytes por color).", "Error de bloque", MB_ICONERROR);
        return;
    }

    totalColores = (int)(lenLimpio / HEX_LEN);
    if (totalColores > MAX_COLORS) {
        char msg[128];
        sprintf(msg, "Máximo 15 colores permitidos. Pegaste datos para %d.", totalColores);
        MessageBoxA(state->hwnd, msg, "Límite excedido", MB_ICONERROR);
        return;
    }

    state->colorCount = totalColores;
    for (i = 0; i < (size_t)totalColores; ++i) {
        memcpy(state->colores[i].hexRaw, limpio + (i * HEX_LEN), HEX_LEN);
        state->colores[i].hexRaw[HEX_LEN] = '\0';
    }

    ActualizarInterfaz(state);
}

static void CopiarHex(AppState *state) {
    char contenido[MAX_HEX_TOTAL + 1];
    GetWindowTextA(state->editHex, contenido, sizeof(contenido));

    if (contenido[0] == '\0') {
        MessageBoxA(state->hwnd, "No hay valores para copiar.", "Copiar", MB_ICONINFORMATION);
        return;
    }

    if (SetClipboardTextA(state->hwnd, contenido)) {
        MessageBoxA(state->hwnd, "¡Valores en Little Endian copiados al portapapeles!", "Éxito", MB_ICONINFORMATION);
    }
}

static void CrearControles(AppState *state, HWND hwnd, HINSTANCE hInst) {
    const int btnW = 86;
    const int btnH = 42;
    const int gapX = 16;
    const int gapY = 14;
    const int startX = 42;
    const int startY = 72;
    int i;

    state->hwnd = hwnd;

    state->fontTitle = CreateFontA(
        -15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );
    state->fontNormal = CreateFontA(
        -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );
    state->fontMono = CreateFontA(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas"
    );

    HWND lblTitle = CreateWindowExA(
        0, "STATIC", "Selector Visual de Colores Halo 2 (Little Endian: BBGGRRAA)",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, 12, 560, 24, hwnd, NULL, hInst, NULL
    );
    SendMessageA(lblTitle, WM_SETFONT, (WPARAM)state->fontTitle, TRUE);

    state->groupColors = CreateWindowExA(
        0, "BUTTON", " Casillas de Color (Máx. 15) ",
        WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        20, 44, 560, 210, hwnd, NULL, hInst, NULL
    );
    SendMessageA(state->groupColors, WM_SETFONT, (WPARAM)state->fontNormal, TRUE);

    for (i = 0; i < MAX_COLORS; ++i) {
        int row = i / 5;
        int col = i % 5;
        int x = startX + col * (btnW + gapX);
        int y = startY + row * (btnH + gapY);

        state->colorButtons[i] = CreateWindowExA(
            0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_TABSTOP | BS_OWNERDRAW,
            x, y, btnW, btnH,
            hwnd, (HMENU)(INT_PTR)(ID_BTN_COLOR_BASE + i), hInst, NULL
        );
    }

    HWND lblHex = CreateWindowExA(
        0, "STATIC", "Valores Hexadecimales Memoria/Assembly (Little Endian):",
        WS_CHILD | WS_VISIBLE,
        20, 268, 560, 20, hwnd, NULL, hInst, NULL
    );
    SendMessageA(lblHex, WM_SETFONT, (WPARAM)state->fontTitle, TRUE);

    state->editHex = CreateWindowExA(
        WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP,
        20, 292, 560, 28,
        hwnd, (HMENU)ID_EDIT_HEX, hInst, NULL
    );
    SendMessageA(state->editHex, WM_SETFONT, (WPARAM)state->fontMono, TRUE);

    state->btnCopy = CreateWindowExA(
        0, "BUTTON", "Copiar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
        185, 336, 105, 32,
        hwnd, (HMENU)ID_BTN_COPY, hInst, NULL
    );
    SendMessageA(state->btnCopy, WM_SETFONT, (WPARAM)state->fontNormal, TRUE);

    state->btnPaste = CreateWindowExA(
        0, "BUTTON", "Pegar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
        310, 336, 105, 32,
        hwnd, (HMENU)ID_BTN_PASTE, hInst, NULL
    );
    SendMessageA(state->btnPaste, WM_SETFONT, (WPARAM)state->fontNormal, TRUE);
}

static void DibujarBotonColor(AppState *state, const DRAWITEMSTRUCT *dis) {
    int idx = (int)dis->CtlID - ID_BTN_COLOR_BASE;
    BOOL enabled;
    HBRUSH brush;
    COLORREF borderCol;
    HPEN pen;
    HGDIOBJ oldPen, oldBrush;

    if (idx < 0 || idx >= MAX_COLORS) {
        return;
    }

    enabled = IsWindowEnabled(dis->hwndItem);
    brush = (enabled && state->colorBrushes[idx])
        ? state->colorBrushes[idx]
        : GetSysColorBrush(COLOR_BTNFACE);

    FillRect(dis->hDC, &dis->rcItem, brush);

    borderCol = (dis->itemState & ODS_FOCUS)
        ? RGB(43, 108, 176)
        : RGB(130, 130, 130);
    pen = CreatePen(PS_SOLID, 1, borderCol);
    oldPen = SelectObject(dis->hDC, pen);
    oldBrush = SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
    Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(pen);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState *state = (AppState *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_NCCREATE: {
        CREATESTRUCTA *cs = (CREATESTRUCTA *)lParam;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
    case WM_CREATE:
        if (state) {
            CREATESTRUCTA *cs = (CREATESTRUCTA *)lParam;
            CrearControles(state, hwnd, cs->hInstance);
            ActualizarInterfaz(state);
        }
        return 0;

    case WM_DRAWITEM:
        if (state) {
            DibujarBotonColor(state, (const DRAWITEMSTRUCT *)lParam);
            return TRUE;
        }
        break;

    case WM_COMMAND:
        if (!state) break;
        {
            int ctrlId = LOWORD(wParam);
            if (ctrlId >= ID_BTN_COLOR_BASE && ctrlId < ID_BTN_COLOR_BASE + MAX_COLORS) {
                SeleccionarNuevoColor(state, ctrlId - ID_BTN_COLOR_BASE);
            } else if (ctrlId == ID_BTN_COPY) {
                CopiarHex(state);
            } else if (ctrlId == ID_BTN_PASTE) {
                PegarHex(state);
            }
        }
        return 0;

    case WM_DESTROY:
        if (state) {
            ClearColorBrushes(state);
            if (state->fontTitle) DeleteObject(state->fontTitle);
            if (state->fontNormal) DeleteObject(state->fontNormal);
            if (state->fontMono) DeleteObject(state->fontMono);
        }
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    AppState state;
    WNDCLASSEXA wc;
    DWORD style;
    RECT rc;
    HWND hwnd;
    MSG msg;
    int k;

    (void)hPrevInstance;
    (void)lpCmdLine;

    ZeroMemory(&state, sizeof(state));
    for (k = 0; k < 16; ++k) {
        state.customColors[k] = RGB(255, 255, 255);
    }

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "Halo2ColorManagerWndClass";

    if (!RegisterClassExA(&wc)) {
        return 1;
    }

    style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    rc.left = 0;
    rc.top = 0;
    rc.right = WINDOW_WIDTH;
    rc.bottom = WINDOW_HEIGHT;
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    hwnd = CreateWindowExA(
        0,
        wc.lpszClassName,
        "Halo 2 Color Manager (Little Endian BBGGRAA) - ZARF",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hInstance, &state
    );

    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return (int)msg.wParam;
}
