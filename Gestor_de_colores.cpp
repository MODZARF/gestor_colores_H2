#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cctype>

#pragma comment(lib, "comdlg32.lib")

namespace {

constexpr int WINDOW_WIDTH = 620;
constexpr int WINDOW_HEIGHT = 440;
constexpr int MAX_COLORS = 15;

constexpr int ID_BTN_COLOR_BASE = 1000; // 1000..1014
constexpr int ID_EDIT_HEX = 2001;
constexpr int ID_BTN_COPY = 2002;
constexpr int ID_BTN_PASTE = 2003;

struct ColorEntry {
    std::wstring hexRaw; // Formato en memoria: BBGGRRAA (8 caracteres hex)
};

struct AppState {
    HWND hwnd = nullptr;
    HWND groupColors = nullptr;
    HWND editHex = nullptr;
    HWND btnCopy = nullptr;
    HWND btnPaste = nullptr;
    HWND colorButtons[MAX_COLORS] = { nullptr };
    HBRUSH colorBrushes[MAX_COLORS] = { nullptr };
    HFONT fontTitle = nullptr;
    HFONT fontNormal = nullptr;
    HFONT fontMono = nullptr;
    COLORREF customColors[16] = { RGB(255, 255, 255) };
    std::vector<ColorEntry> colores;
};

int HexByteToInt(const std::wstring& hex2) {
    return static_cast<int>(std::wcstol(hex2.c_str(), nullptr, 16));
}

std::wstring FormatBBGGRRAA(int b, int g, int r, const std::wstring& alphaHex) {
    std::wostringstream oss;
    oss << std::uppercase << std::hex << std::setfill(L'0')
        << std::setw(2) << (b & 0xFF)
        << std::setw(2) << (g & 0xFF)
        << std::setw(2) << (r & 0xFF)
        << alphaHex;
    return oss.str();
}

void ClearColorBrushes(AppState* state) {
    for (int i = 0; i < MAX_COLORS; ++i) {
        if (state->colorBrushes[i]) {
            DeleteObject(state->colorBrushes[i]);
            state->colorBrushes[i] = nullptr;
        }
    }
}

void ActualizarInterfaz(AppState* state) {
    ClearColorBrushes(state);

    std::wstring cadenaCompleta;
    cadenaCompleta.reserve(state->colores.size() * 8);

    for (int i = 0; i < MAX_COLORS; ++i) {
        if (i < static_cast<int>(state->colores.size())) {
            const std::wstring& hexRaw = state->colores[i].hexRaw;
            cadenaCompleta += hexRaw;

            int b = HexByteToInt(hexRaw.substr(0, 2));
            int g = HexByteToInt(hexRaw.substr(2, 2));
            int r = HexByteToInt(hexRaw.substr(4, 2));

            COLORREF rgbCol = RGB(r, g, b);
            state->colorBrushes[i] = CreateSolidBrush(rgbCol);
            EnableWindow(state->colorButtons[i], TRUE);
        } else {
            EnableWindow(state->colorButtons[i], FALSE);
        }
        InvalidateRect(state->colorButtons[i], nullptr, TRUE);
    }

    SetWindowTextW(state->editHex, cadenaCompleta.c_str());
}

void SeleccionarNuevoColor(AppState* state, int idx) {
    if (idx < 0 || idx >= static_cast<int>(state->colores.size())) {
        return;
    }

    const std::wstring& hexRaw = state->colores[idx].hexRaw;
    int bInit = HexByteToInt(hexRaw.substr(0, 2));
    int gInit = HexByteToInt(hexRaw.substr(2, 2));
    int rInit = HexByteToInt(hexRaw.substr(4, 2));
    std::wstring alphaOriginal = hexRaw.substr(6, 2);

    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = state->hwnd;
    cc.lpCustColors = state->customColors;
    cc.rgbResult = RGB(rInit, gInit, bInit);
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;

    if (ChooseColorW(&cc)) {
        int r = GetRValue(cc.rgbResult);
        int g = GetGValue(cc.rgbResult);
        int b = GetBValue(cc.rgbResult);

        state->colores[idx].hexRaw = FormatBBGGRRAA(b, g, r, alphaOriginal);
        ActualizarInterfaz(state);
    }
}

std::wstring GetClipboardTextW(HWND hwnd, bool* ok) {
    *ok = false;
    if (!OpenClipboard(hwnd)) {
        return L"";
    }

    std::wstring result;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        const wchar_t* pszText = static_cast<const wchar_t*>(GlobalLock(hData));
        if (pszText) {
            result.assign(pszText);
            GlobalUnlock(hData);
            *ok = true;
        }
    }
    CloseClipboard();
    return result;
}

bool SetClipboardTextW(HWND hwnd, const std::wstring& text) {
    if (!OpenClipboard(hwnd)) {
        return false;
    }
    EmptyClipboard();

    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hGlob = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hGlob) {
        CloseClipboard();
        return false;
    }

    void* pDst = GlobalLock(hGlob);
    if (pDst) {
        memcpy(pDst, text.c_str(), bytes);
        GlobalUnlock(hGlob);
    }

    if (!SetClipboardData(CF_UNICODETEXT, hGlob)) {
        GlobalFree(hGlob);
        CloseClipboard();
        return false;
    }

    CloseClipboard();
    return true;
}

void PegarHex(AppState* state) {
    bool ok = false;
    std::wstring raw = GetClipboardTextW(state->hwnd, &ok);
    if (!ok) {
        MessageBoxW(state->hwnd, L"El portapapeles está vacío o no contiene texto válido.", L"Atención", MB_ICONWARNING);
        return;
    }

    std::wstring limpio;
    limpio.reserve(raw.size());
    for (wchar_t ch : raw) {
        if (!iswspace(ch)) {
            limpio.push_back(static_cast<wchar_t>(towupper(ch)));
        }
    }

    if (limpio.empty()) {
        return;
    }

    for (wchar_t ch : limpio) {
        bool esHex = (ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'F');
        if (!esHex) {
            MessageBoxW(state->hwnd, L"El texto contiene caracteres no hexadecimales válidos.", L"Error de formato", MB_ICONERROR);
            return;
        }
    }

    if (limpio.size() % 8 != 0) {
        MessageBoxW(state->hwnd, L"La longitud debe ser múltiplo de 8 caracteres (4 bytes por color).", L"Error de bloque", MB_ICONERROR);
        return;
    }

    int totalColores = static_cast<int>(limpio.size() / 8);
    if (totalColores > MAX_COLORS) {
        std::wstring msg = L"Máximo 15 colores permitidos. Pegaste datos para " + std::to_wstring(totalColores) + L".";
        MessageBoxW(state->hwnd, msg.c_str(), L"Límite excedido", MB_ICONERROR);
        return;
    }

    std::vector<ColorEntry> nuevos;
    nuevos.reserve(totalColores);
    for (int i = 0; i < totalColores; ++i) {
        nuevos.push_back(ColorEntry{ limpio.substr(static_cast<size_t>(i) * 8, 8) });
    }

    state->colores = std::move(nuevos);
    ActualizarInterfaz(state);
}

void CopiarHex(AppState* state) {
    int len = GetWindowTextLengthW(state->editHex);
    if (len <= 0) {
        MessageBoxW(state->hwnd, L"No hay valores para copiar.", L"Copiar", MB_ICONINFORMATION);
        return;
    }

    std::wstring contenido(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(state->editHex, &contenido[0], len + 1);
    contenido.resize(static_cast<size_t>(len));

    if (SetClipboardTextW(state->hwnd, contenido)) {
        MessageBoxW(state->hwnd, L"¡Valores en Little Endian copiados al portapapeles!", L"Éxito", MB_ICONINFORMATION);
    }
}

void CrearControles(AppState* state, HWND hwnd) {
    state->hwnd = hwnd;

    state->fontTitle = CreateFontW(
        -15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    state->fontNormal = CreateFontW(
        -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    state->fontMono = CreateFontW(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
    );

    HWND lblTitle = CreateWindowExW(
        0, L"STATIC", L"Selector Visual de Colores Halo 2 (Little Endian: BBGGRRAA)",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, 12, 560, 24, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(lblTitle, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontTitle), TRUE);

    state->groupColors = CreateWindowExW(
        0, L"BUTTON", L" Casillas de Color (Máx. 15) ",
        WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        20, 44, 560, 210, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(state->groupColors, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontNormal), TRUE);

    const int btnW = 86;
    const int btnH = 42;
    const int gapX = 16;
    const int gapY = 14;
    const int startX = 42;
    const int startY = 72;

    for (int i = 0; i < MAX_COLORS; ++i) {
        int row = i / 5;
        int col = i % 5;
        int x = startX + col * (btnW + gapX);
        int y = startY + row * (btnH + gapY);

        state->colorButtons[i] = CreateWindowExW(
            0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_TABSTOP | BS_OWNERDRAW,
            x, y, btnW, btnH,
            hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BTN_COLOR_BASE + i)),
            GetModuleHandleW(nullptr),
            nullptr
        );
    }

    HWND lblHex = CreateWindowExW(
        0, L"STATIC", L"Valores Hexadecimales Memoria/Assembly (Little Endian):",
        WS_CHILD | WS_VISIBLE,
        20, 268, 560, 20, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(lblHex, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontTitle), TRUE);

    state->editHex = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP,
        20, 292, 560, 28,
        hwnd, reinterpret_cast<HMENU>(ID_EDIT_HEX), GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(state->editHex, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontMono), TRUE);

    state->btnCopy = CreateWindowExW(
        0, L"BUTTON", L"Copiar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
        185, 336, 105, 32,
        hwnd, reinterpret_cast<HMENU>(ID_BTN_COPY), GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(state->btnCopy, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontNormal), TRUE);

    state->btnPaste = CreateWindowExW(
        0, L"BUTTON", L"Pegar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
        310, 336, 105, 32,
        hwnd, reinterpret_cast<HMENU>(ID_BTN_PASTE), GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(state->btnPaste, WM_SETFONT, reinterpret_cast<WPARAM>(state->fontNormal), TRUE);
}

void DibujarBotonColor(AppState* state, const DRAWITEMSTRUCT* dis) {
    int idx = static_cast<int>(dis->CtlID) - ID_BTN_COLOR_BASE;
    if (idx < 0 || idx >= MAX_COLORS) {
        return;
    }

    BOOL enabled = IsWindowEnabled(dis->hwndItem);
    HBRUSH brush = (enabled && state->colorBrushes[idx])
        ? state->colorBrushes[idx]
        : GetSysColorBrush(COLOR_BTNFACE);

    FillRect(dis->hDC, &dis->rcItem, brush);

    COLORREF borderCol = (dis->itemState & ODS_FOCUS)
        ? RGB(43, 108, 176)
        : RGB(130, 130, 130);
    HPEN pen = CreatePen(PS_SOLID, 1, borderCol);
    HGDIOBJ oldPen = SelectObject(dis->hDC, pen);
    HGDIOBJ oldBrush = SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
    Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(pen);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLPWL_USERDATA));

    switch (msg) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* createdState = static_cast<AppState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLPWL_USERDATA, reinterpret_cast<LONG_PTR>(createdState));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    case WM_CREATE:
        if (state) {
            CrearControles(state, hwnd);
            ActualizarInterfaz(state);
        }
        return 0;

    case WM_DRAWITEM:
        if (state) {
            DibujarBotonColor(state, reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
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

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    AppState state;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"Halo2ColorManagerWndClass";

    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{ 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT };
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    HWND hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"Halo 2 Color Manager (Little Endian BBGGRAA) - ZARF",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInstance, &state
    );

    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return static_cast<int>(msg.wParam);
}
