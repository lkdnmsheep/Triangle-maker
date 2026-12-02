//中文适配MinGW编译指令：g++ -o TriangleMaker.exe main.cpp -static -fexec-charset=GBK -finput-charset=UTF-8 -lgdi32
#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>
#include <vector>
#include <string>
#include <iomanip>
#include <algorithm>

#if defined(_WIN32)
#include <windows.h>
#endif

#if defined(_MSC_VER) && _MSC_VER >= 1900
#pragma execution_character_set("utf-8")
#endif

constexpr double PI  = 3.14159265358979323846;
constexpr double DEG = PI / 180.0;
constexpr double EPS = 1e-9;

//图形颜色常量
CONST COLORREF color_bg = RGB(250, 250, 250);
CONST COLORREF color_fill = RGB(219, 234, 254);
CONST COLORREF color_pen = RGB(29, 78, 216);
CONST COLORREF color_cornerA = RGB(220, 38, 38);
CONST COLORREF color_cornerB = RGB(22, 163, 74);
CONST COLORREF color_cornerC = RGB(124, 58, 237);
CONST COLORREF color_text = RGB(60, 60, 60);
const char color_cornerA_SVG[8] = "#dc2626";
const char color_cornerB_SVG[8] = "#16a34a";
const char color_cornerC_SVG[8] = "#7c3aed";
const char color_bgFill_SVG[8] = "#fbfbfb";
const char color_triangleFill_SVG[8] = "#dbeafe";
const char color_stroke_SVG[8] = "#1d4ed8";

static double rad(double d) { return d * DEG; }
static double deg(double r) { return r / DEG; }

struct Pt { double x = 0.0, y = 0.0; };
struct Triangle { Pt A, B, C; };

static double dist(const Pt& p, const Pt& q) {
    return std::hypot(p.x - q.x, p.y - q.y);
}

static double angleAt(const Pt& P, const Pt& Q, const Pt& R) {
    double ux = Q.x - P.x, uy = Q.y - P.y;
    double vx = R.x - P.x, vy = R.y - P.y;
    double nu = std::hypot(ux, uy), nv = std::hypot(vx, vy);
    if (nu < EPS || nv < EPS) return 0.0;
    double cs = (ux * vx + uy * vy) / (nu * nv);
    cs = std::max(-1.0, std::min(1.0, cs));
    return deg(std::acos(cs));
}

// ==================== 由角构造三角形 ====================
static bool fromTwoAngles(double Ad, double Bd, double c, Triangle& out) {
    if (!(c > 0.0) || Ad <= 0.0 || Bd <= 0.0 || Ad + Bd >= 180.0) return false;
    double A = rad(Ad), B = rad(Bd);
    double C = PI - A - B;
    double b = c * std::sin(B) / std::sin(C);
    out.A = { 0.0, 0.0 };
    out.B = { c,   0.0 };
    out.C = { b * std::cos(A), b * std::sin(A) };
    return true;
}

// SSA：可能 0/1/2 解
static std::vector<Triangle> fromSSA(double a, double b, double Ad, std::string& msg) {
    std::vector<Triangle> res;
    if (!(a > 0.0) || !(b > 0.0)) { msg = "边长必须为正数。(it must be > 0)";        return res; }
    if (Ad <= 0.0 || Ad >= 180.0) { msg = "角度必须在 (0,180) 内。(0 < x < 180)";  return res; }

    double A = rad(Ad);
    double sinB = b * std::sin(A) / a;
    if (sinB > 1.0 + 1e-12) { msg = "无解：b*sinA > a，边 a 太短。(Side a is too short)"; return res; }
    sinB = std::min(sinB, 1.0);

    double B1 = std::asin(sinB);
    std::vector<double> cand{ B1 };
    if (std::fabs((PI - B1) - B1) > 1e-12) cand.push_back(PI - B1);

    for (double B : cand) {
        double C = PI - A - B;
        if (C <= 1e-12) continue;
        double c = a * std::sin(C) / std::sin(A);
        Triangle t;
        if (fromTwoAngles(deg(A), deg(B), c, t)) res.push_back(t);
    }
    if (res.empty()) msg = "无解：无法构成三角形。(can't make the triangle)";
    return res;
}

// SSS：已知三边 a=BC、b=CA、c=AB（余弦定理）
static bool fromSSS(double a, double b, double c, Triangle& out, std::string& msg) {
    if (!(a > 0.0) || !(b > 0.0) || !(c > 0.0)) {
        msg = "边长必须为正数。(it must be > 0)";
        return false;
    }
    // 三角形不等式：任意两边之和必须严格大于第三边
    if (a + b <= c + 1e-9 || a + c <= b + 1e-9 || b + c <= a + 1e-9) {
        msg = "不满足三角形不等式（任意两边之和必须大于第三边）(The sum of any two sides > the third side)";
        return false;
    }
    // A 是边 b=CA 和 c=AB 的夹角
    double cosA = (b * b + c * c - a * a) / (2.0 * b * c);
    cosA = std::max(-1.0, std::min(1.0, cosA));
    double A = std::acos(cosA);            // 弧度

    out.A = { 0.0, 0.0 };
    out.B = { c,   0.0 };
    out.C = { b * std::cos(A), b * std::sin(A) };
    return true;
}

// ==================== 输出：控制台字符画 ====================
static void drawConsole(const Triangle& t, const std::string& title) {
    const int nc = 72;              // 列数
    const int nr = 34;              // 行数（每行高按 2 个字符宽计算）

    double minx = std::min({ t.A.x, t.B.x, t.C.x });
    double maxx = std::max({ t.A.x, t.B.x, t.C.x });
    double miny = std::min({ t.A.y, t.B.y, t.C.y });
    double maxy = std::max({ t.A.y, t.B.y, t.C.y });
    double w = std::max(maxx - minx, 1e-6);
    double h = std::max(maxy - miny, 1e-6);

    double Wp = nc * 1.0;           // 物理宽度（以字符宽为 1 单位）
    double Hp = nr * 2.0;           // 物理高度（以字符高为 2 单位）
    double s  = std::min(Wp * 0.9 / w, Hp * 0.9 / h);
    double offX = (Wp - w * s) / 2.0;
    double offY = (Hp - h * s) / 2.0;

    auto MX = [&](const Pt& p) { return offX + (p.x - minx) * s; };
    auto MY = [&](const Pt& p) { return Hp - offY - (p.y - miny) * s; }; // y 轴翻转

    double ax = MX(t.A), ay = MY(t.A);
    double bx = MX(t.B), by = MY(t.B);
    double cx = MX(t.C), cy = MY(t.C);

    auto cross = [](double x1, double y1, double x2, double y2, double px, double py) {
        return (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1);
    };
    auto segDist = [](double x1, double y1, double x2, double y2, double px, double py) {
        double dx = x2 - x1, dy = y2 - y1;
        double L2 = dx * dx + dy * dy;
        if (L2 < 1e-12) return std::hypot(px - x1, py - y1);
        double tt = ((px - x1) * dx + (py - y1) * dy) / L2;
        tt = std::max(0.0, std::min(1.0, tt));
        return std::hypot(px - (x1 + tt * dx), py - (y1 + tt * dy));
    };

    std::vector<std::string> grid(nr, std::string(nc, ' '));
    const double tol = 1e-6;

    for (int r = 0; r < nr; ++r) {
        for (int c = 0; c < nc; ++c) {
            double x = c + 0.5;
            double y = r * 2.0 + 1.0;
            double d1 = cross(ax, ay, bx, by, x, y);
            double d2 = cross(bx, by, cx, cy, x, y);
            double d3 = cross(cx, cy, ax, ay, x, y);
            bool inside = (d1 >= -tol && d2 >= -tol && d3 >= -tol) ||
                          (d1 <=  tol && d2 <=  tol && d3 <=  tol);
            double dmin = std::min({ segDist(ax, ay, bx, by, x, y),
                                     segDist(bx, by, cx, cy, x, y),
                                     segDist(cx, cy, ax, ay, x, y) });
            if (inside)      grid[r][c] = '.';
            if (dmin < 0.9)  grid[r][c] = '#';   // 边界优先
        }
    }

    auto label = [&](const Pt& p, char ch) {
        int cc = (int)std::lround(MX(p) - 0.5);
        int rr = (int)std::lround((MY(p) - 1.0) / 2.0);
        cc = std::max(0, std::min(nc - 1, cc));
        rr = std::max(0, std::min(nr - 1, rr));
        grid[rr][cc] = ch;
    };
    label(t.A, 'A');
    label(t.B, 'B');
    label(t.C, 'C');

    std::cout << "\n---------- " << title << " ----------\n";
    for (const auto& line : grid) std::cout << line << "\n";
}

// ==================== 输出：SVG 文件（可选） ====================
static void writeSVG(const Triangle& t, const std::string& fname) {
    const double W = 640.0, H = 640.0, M = 90.0;
    double minx = std::min({ t.A.x, t.B.x, t.C.x });
    double maxx = std::max({ t.A.x, t.B.x, t.C.x });
    double miny = std::min({ t.A.y, t.B.y, t.C.y });
    double maxy = std::max({ t.A.y, t.B.y, t.C.y });
    double w = std::max(maxx - minx, 1e-9);
    double h = std::max(maxy - miny, 1e-9);
    double s  = std::min((W - 2 * M) / w, (H - 2 * M) / h);
    double ox = (W - w * s) / 2.0;
    double oy = (H - h * s) / 2.0;

    auto X = [&](double x) { return ox + (x - minx) * s; };
    auto Y = [&](double y) { return H - oy - (y - miny) * s; };

    std::ofstream f(fname);
    f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    f << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << W << "\" height=\"" << H
      << "\" viewBox=\"0 0 " << W << " " << H << "\">\n";
    f << "  <rect width=\"100%\" height=\"100%\" fill=\"" << color_bgFill_SVG << "\"/>\n";
    f << "  <polygon points=\""
      << X(t.A.x) << "," << Y(t.A.y) << " "
      << X(t.B.x) << "," << Y(t.B.y) << " "
      << X(t.C.x) << "," << Y(t.C.y)
      << "\" fill=\"" << color_triangleFill_SVG << "\" stroke=\"" << color_stroke_SVG << "\" stroke-width=\"2.5\""
      << " stroke-linejoin=\"round\"/>\n";

    struct Node { Pt p; const char* name; const char* color; };
    Node nodes[3] = { { t.A, "A", color_cornerA_SVG },
                      { t.B, "B", color_cornerB_SVG },
                      { t.C, "C", color_cornerC_SVG } };

    for (const Node& nd : nodes)
        f << "  <circle cx=\"" << X(nd.p.x) << "\" cy=\"" << Y(nd.p.y)
          << "\" r=\"4\" fill=\"" << nd.color << "\"/>\n";

    for (const Node& nd : nodes)
        f << "  <text x=\"" << X(nd.p.x) + 12 << "\" y=\"" << Y(nd.p.y) - 12
          << "\" font-family=\"sans-serif\" font-size=\"22\" font-weight=\"bold\""
          << " fill=\"" << nd.color << "\">" << nd.name << "</text>\n";

    f << "</svg>\n";
}

// ==================== 输出：Windows 窗口 ====================
#if defined(_WIN32)
static Triangle    gTri;
static std::string gTitle;

static LRESULT CALLBACK TriWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        int W = std::max((int)(rc.right - rc.left), 50);
        int H = std::max((int)(rc.bottom - rc.top), 50);

        HBRUSH bg = CreateSolidBrush(color_bg);
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        const Triangle& t = gTri;
        double minx = std::min({ t.A.x, t.B.x, t.C.x });
        double maxx = std::max({ t.A.x, t.B.x, t.C.x });
        double miny = std::min({ t.A.y, t.B.y, t.C.y });
        double maxy = std::max({ t.A.y, t.B.y, t.C.y });
        double w = std::max(maxx - minx, 1e-6);
        double h = std::max(maxy - miny, 1e-6);
        int pad = 80.0;
        int bottom = 96.0;//底部预留空间
        double s = std::min((W - 2 * pad) / w, (H - 2 * pad - bottom) / h);
        if (s <= 0) s = 1.0;
        double offX = (W - w * s) / 2.0;
        double offY = (H - h * s - bottom) / 2.0;

        auto X = [&](const Pt& p) { return (int)std::lround(offX + (p.x - minx) * s); };
        auto Y = [&](const Pt& p) { return (int)std::lround(H - bottom - offY - (p.y - miny) * s); };

        POINT pts[3] = { { X(t.A), Y(t.A) }, { X(t.B), Y(t.B) }, { X(t.C), Y(t.C) } };

        HBRUSH fill = CreateSolidBrush(color_fill);
        HPEN   pen  = CreatePen(PS_SOLID, 3, color_pen);
        HGDIOBJ ob  = SelectObject(hdc, fill);
        HGDIOBJ op  = SelectObject(hdc, pen);
        Polygon(hdc, pts, 3);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(fill);
        DeleteObject(pen);

        SetBkMode(hdc, TRANSPARENT);
        HFONT font = CreateFontA(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Arial");
        HGDIOBJ of = SelectObject(hdc, font);

        struct V { Pt p; const char* name; COLORREF col; };
        V vs[3] = { { t.A, "A", color_cornerA },
                    { t.B, "B", color_cornerB },
                    { t.C, "C", color_cornerC } };
        for (const V& v : vs) {
            int px = X(v.p), py = Y(v.p);
            HBRUSH b = CreateSolidBrush(v.col);
            HGDIOBJ obb = SelectObject(hdc, b);
            HGDIOBJ opp = SelectObject(hdc, GetStockObject(NULL_PEN));
            Ellipse(hdc, px - 5, py - 5, px + 5, py + 5);
            SelectObject(hdc, opp);
            SelectObject(hdc, obb);
            DeleteObject(b);

            SetTextColor(hdc, v.col);
            TextOutA(hdc, px + 10, py - 32, v.name, 1);
        }
        SelectObject(hdc, of);
        DeleteObject(font);

        // 底部边长/角度信息
        std::ostringstream oss;
        double S = (dist(t.B, t.C) + dist(t.C, t.A) + dist(t.A, t.B)) / 2.0;
        double area = sqrt(S * (S - dist(t.B, t.C)) * (S - dist(t.C, t.A)) * (S - dist(t.A, t.B)));   // 海伦公式   
        oss << std::fixed << std::setprecision(3);
        oss << "a=BC=" << dist(t.B, t.C) << "  b=CA=" << dist(t.C, t.A)
            << "  c=AB=" << dist(t.A, t.B) << "  "
            << "∠A=" << std::setprecision(2) << angleAt(t.A, t.B, t.C) << "°"
            << "  ∠B=" << angleAt(t.B, t.A, t.C) << "°"
            << "  ∠C=" << angleAt(t.C, t.A, t.B) << "°"
            << "\nC=" << dist(t.B, t.C) + dist(t.C, t.A) + dist(t.A, t.B)
            << "  S=" << area;
        std::string info = oss.str();

        HFONT f2 = CreateFontA(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Consolas");
        HGDIOBJ of2 = SelectObject(hdc, f2);
        SetTextColor(hdc, RGB(60, 60, 60));

        RECT textRect = { 20, H - bottom + 8, W - 20, H - 8 };
        DrawTextA(hdc, info.c_str(), -1, &textRect,
                  DT_LEFT | DT_TOP);      // DrawText 自动识别 \n
        // 若还希望「单行太长时按空格自动折行」，再加 DT_WORDBREAK：
        //   DT_LEFT | DT_TOP | DT_WORDBREAK

        SelectObject(hdc, of2);
        DeleteObject(f2);

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static void showWindow(const Triangle& t, const std::string& title) {
    gTri = t;
    gTitle = title;

    HINSTANCE hInst = GetModuleHandleA(NULL);
    const char* CLASS_NAME = "TriDrawWindowClass";

    static bool registered = false;
    if (!registered) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc   = TriWndProc;
        wc.hInstance     = hInst;
        wc.lpszClassName = CLASS_NAME;
        wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
        if (!RegisterClassA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            std::cout << "注册窗口类失败。(Error: Fail to register window class)\n";
            return;
        }
        registered = true;
    }

    RECT wr = { 0, 0, 760, 740 };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowExA(0, CLASS_NAME, gTitle.c_str(), WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                wr.right - wr.left, wr.bottom - wr.top,
                                NULL, NULL, hInst, NULL);
    if (!hwnd) { std::cout << "创建窗口失败。(Error: Fail to create the window)\n"; return; }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}
#endif

// ==================== 控制台信息输出 ====================
static void printTriangle(const Triangle& t, const std::string& title) {
    double S = (dist(t.B, t.C) + dist(t.C, t.A) + dist(t.A, t.B)) / 2.0;
    double area = sqrt(S * (S - dist(t.B, t.C)) * (S - dist(t.C, t.A)) * (S - dist(t.A, t.B)));   // 海伦公式
    std::cout << "\n---------- " << title << " ----------\n";
    std::cout << "顶点坐标(vertex coordinates)（A 在原点，B 在 x 轴上）(A(0,0) , B on x-axis)：\n"
              << "  A = (" << t.A.x << ", " << t.A.y << ")\n"
              << "  B = (" << t.B.x << ", " << t.B.y << ")\n"
              << "  C = (" << t.C.x << ", " << t.C.y << ")\n"
              << "边长(length)：a=BC=" << dist(t.B, t.C)
              << "   b=CA=" << dist(t.C, t.A)
              << "   c=AB=" << dist(t.A, t.B) << "\n"
              << "角度(Angle)：A=" << angleAt(t.A, t.B, t.C) << "°"
              << "   B=" << angleAt(t.B, t.A, t.C) << "°"
              << "   C=" << angleAt(t.C, t.A, t.B) << "°\n"
              << "周长(C)：" << dist(t.B, t.C) + dist(t.C, t.A) + dist(t.A, t.B)
              << "   面积(S)：" << area << "\n";

}

// ==================== 主程序 ====================
int main() {

/*
    #if defined(_WIN32)
        SetConsoleOutputCP(CP_UTF8);
    #endif
*/

    std::cout << "========================================================================\n"
              << "                     三角形生成器  Triangle maker\n"
              << "========================================================================\n"
              << "已知条件类型 (The conditional type)：\n"
              << "  1) 两个角              (AA 形状确定、大小任意 Fixed shape, flexible size)\n"
              << "  2) 两边及其夹角         (SAS)\n"
              << "  3) 两边及其中一边的对角  (SSA，可能有两解 may be two solutions)\n"
              << "  4) 三条边              (SSS)\n"
              << "请选择(Choose from) (1/2/3/4): ";

    int type = 0;
    if (!(std::cin >> type)) {
        std::cerr << "输入格式错误！(TypeError)\n";
        system("pause>nul");
        return 0;
    }

    std::vector<Triangle>    tris;
    std::vector<std::string> notes;

    if (type == 1) {
        double A, B, c;
        std::cout << "请输入角 A 和角 B（单位：度）(enter angle A and angle B unit:degree)：";
        if (!(std::cin >> A >> B)) {
            std::cerr << "输入格式错误！(TypeError)\n";
            system("pause>nul");
            return 0;
        }
        if (A <= 0 || B <= 0 || A + B >= 180.0) {
            std::cout << "错误：两个角必须为正，且 A+B < 180°(need to be > 0 and A+B < 180°)\n";
            system("pause>nul");
            return 1;
        }
        std::cout << std::fixed << std::setprecision(4);
        std::cout << "第三个角(3rd) C = " << 180.0 - A - B << "°\n"
                  << "由 AA 相似条件：任取一条边长即可确定图形。\n"
                  << "请输入边 AB 的长度 c(Enter AB=c=..)（>0）：";
        if (!(std::cin >> c) || c <= 0) { c = 10.0; std::cin.clear(); }
        Triangle t;
        if (!fromTwoAngles(A, B, c, t)) { std::cout << "参数错误。(Error)\n"; system("pause>nul"); return 1; }
        tris.push_back(t);
        notes.push_back("两个角 (AA 相似)");
    }
    else if (type == 2) {
        double b, c, A;
        std::cout << "请输入边 b=AC、边 c=AB 及它们的夹角 A（度）(Enter b=AC=.. and c=AB=.. and ∠A(°))：";
        if (!(std::cin >> b >> c >> A)) {
            std::cerr << "输入格式错误！(TypeError)\n";
            system("pause>nul");
            return 0;
        }
        if (b <= 0 || c <= 0 || A <= 0 || A >= 180) {
            std::cout << "错误：边长必须为正，夹角在 (0,180) 内。(x>0 and 0 < y <180)\n";
            system("pause>nul");
            return 1;
        }
        Triangle t;
        t.A = { 0.0, 0.0 };
        t.B = { c,   0.0 };
        t.C = { b * std::cos(rad(A)), b * std::sin(rad(A)) };
        tris.push_back(t);
        notes.push_back("两边夹一角 (SAS)");
    }
    else if (type == 3) {
        double a, b, A;
        std::cout << "请输入边 a=BC、边 b=AC 及边 a 的对角 A（度）(Enter a=AB=.. and b=AC=.. and ∠A(°)：";
        if (!(std::cin >> a >> b >> A)) {
            std::cerr << "输入格式错误！(TypeError)\n";
            system("pause>nul");
            return 0;
        }
        std::string msg;
        tris = fromSSA(a, b, A, msg);
        if (tris.empty()) { std::cout << msg << "\n"; system("pause>nul"); return 1; }
        for (size_t i = 0; i < tris.size(); ++i)
            notes.push_back("两边一对角 (SSA) 第 " + std::to_string(i + 1) + " 解");
    } else if (type == 4) {
        double a, b, c;
        std::cout << "请输入边 a=BC、边 b=CA、边 c=AB (Enter a,b,c)：";
        if (!(std::cin >> a >> b >> c)) return 0;
        Triangle t;
        std::string msg;
        if (!fromSSS(a, b, c, t, msg)) {
            std::cout << "错误(Err)：" << msg << "\n";
            system("pause>nul");
            return 1;
        }
        tris.push_back(t);
        notes.push_back("三条边 (SSS)");
    } else {
        std::cout << "无效选择(Invalid selection)。\n";
        system("pause>nul");
        return 1;
    }

    std::cout << "\n选择输出方式：\n"
              << "  1) 控制台字符画ASCII\n"
              << "  2) 图形窗口(Window)（仅 Windows）\n"
              << "  3) 生成 SVG 文件\n"
              << "请选择(Choose from) (1/2/3): ";
    int out = 1;
    std::cin >> out;

    std::cout << std::fixed << std::setprecision(4);
    for (size_t i = 0; i < tris.size(); ++i) {
        std::string title = notes[i];

        if (out == 1) {
            drawConsole(tris[i], title);
            printTriangle(tris[i], title);
        }
        else if (out == 2) {
#if defined(_WIN32)
            std::string wtitle = "Windows图形窗口输出";
            if (tris.size() > 1)
                wtitle += " (Solution " + std::to_string(i + 1) +
                          "/" + std::to_string(tris.size()) + ")";
            showWindow(tris[i], wtitle);   // 关闭窗口后若还有下一解会继续弹出
#else
            std::cout << "窗口模式仅支持 Windows，改用控制台输出。\n";
            drawConsole(tris[i], title);
            printTriangle(tris[i], title);
#endif
        }
        else {
            std::string fname = (tris.size() == 1)
                              ? "triangle.svg"
                              : "triangle" + std::to_string(i + 1) + ".svg";
            writeSVG(tris[i], fname);
            std::cout << "已保存(Save)：" << fname << "\n";
        }
    }
    std::cout << "主程序已结束，按任意键退出(the main program ended)";
    system("pause>nul");
    return 0;
}