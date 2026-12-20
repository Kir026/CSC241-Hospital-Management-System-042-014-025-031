#include "HMS.hpp"
#include "RaylibApp.hpp"
#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <ctime>
#include <exception>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// TTF font support. raylib's default font is a 10px pixel font that looks
// broken when scaled to arbitrary sizes, so all text goes through these
// wrappers which use a real TTF loaded in runRaylibApp().
// ---------------------------------------------------------------------------
static Font g_font = {};

static void UiDrawText(const char* text, int x, int y, int size, Color color) {
    if (g_font.texture.id == 0) {
        DrawText(text, x, y, size, color); // fallback before the font is loaded
        return;
    }
    Vector2 pos;
    pos.x = static_cast<float>(x);
    pos.y = static_cast<float>(y);
    DrawTextEx(g_font, text, pos, static_cast<float>(size), 0.0f, color);
}

static int UiMeasureText(const char* text, int size) {
    if (g_font.texture.id == 0) return MeasureText(text, size);
    return static_cast<int>(MeasureTextEx(g_font, text, static_cast<float>(size), 0.0f).x);
}

// ---------------------------------------------------------------------------
// UI scaling. Everything is laid out in "design units" and the whole frame is
// scaled to the real window size with a matrix. These wrappers convert mouse
// and scissor coordinates between screen pixels and design units.
// ---------------------------------------------------------------------------
static float g_scale = 1.0f;

static Vector2 UiMousePosition() {
    Vector2 m = GetMousePosition();
    m.x /= g_scale;
    m.y /= g_scale;
    return m;
}

static void UiBeginScissor(int x, int y, int w, int h) {
    BeginScissorMode(static_cast<int>(x * g_scale), static_cast<int>(y * g_scale),
                     static_cast<int>(w * g_scale) + 1, static_cast<int>(h * g_scale) + 1);
}

// From here on, every DrawText / MeasureText in this file uses the TTF font,
// and mouse / scissor calls are scale-aware.
#define DrawText UiDrawText
#define MeasureText UiMeasureText
#define GetMousePosition UiMousePosition
#define BeginScissorMode UiBeginScissor

namespace {

// ---------------------------------------------------------------------------
// Palette (healthcare style: deep navy + teal, warm orange call-to-action)
// Change these values to re-theme the whole app.
// ---------------------------------------------------------------------------
const Color BR_DARK   = {9, 38, 62, 255};
const Color BR_TEAL   = {0, 122, 135, 255};
const Color BR_ACCENT = {236, 98, 56, 255};
const Color BR_GREEN  = {38, 166, 126, 255};
const Color BR_AMBER  = {240, 168, 48, 255};
const Color BR_RED    = {214, 69, 80, 255};
const Color BR_INK    = {23, 37, 56, 255};
const Color BR_MUTED  = {112, 127, 146, 255};
const Color BR_LINE   = {228, 234, 241, 255};
const Color BR_CANVAS = {244, 247, 250, 255};
const Color BR_ZEBRA  = {249, 251, 253, 255};
const Color BR_WHITE  = {255, 255, 255, 255};

const float HEADER_H = 72.0f;
const float MARGIN   = 40.0f;
const float ROW_H    = 56.0f;

enum class View { Dashboard, Patients, Doctors, Appointments, Billing };
enum class Form { None, Patient, Doctor, Appointment };

struct Col {
    const char* label;
    float frac;
};

bool g_blocked = false; // true while a modal is open (background ignores mouse)

Rectangle R(float x, float y, float w, float h) {
    Rectangle r;
    r.x = x;
    r.y = y;
    r.width = w;
    r.height = h;
    return r;
}

bool pointIn(Rectangle rect) {
    return !g_blocked && CheckCollisionPointRec(GetMousePosition(), rect);
}

bool clicked(Rectangle rect) {
    return pointIn(rect) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

float rr(Rectangle r, float radius) {
    return std::min(1.0f, radius * 2.0f / std::min(r.width, r.height));
}

std::string textValue(int value) { return std::to_string(value); }

std::string moneyText(std::int64_t cents) {
    std::ostringstream out;
    out << "PKR " << cents / 100 << '.';
    if (cents % 100 < 10) out << '0';
    out << cents % 100;
    return out.str();
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool matches(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return lower(hay).find(lower(needle)) != std::string::npos;
}

std::string initials(const std::string& name) {
    std::string out;
    bool start = true;
    for (char c : name) {
        if (std::isspace(static_cast<unsigned char>(c))) { start = true; continue; }
        if (start && out.size() < 2)
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        start = false;
    }
    return out.empty() ? "?" : out;
}

std::string fit(const std::string& text, int size, float maxW) {
    if (MeasureText(text.c_str(), size) <= maxW) return text;
    std::string s = text;
    while (!s.empty() && MeasureText((s + "...").c_str(), size) > maxW) s.pop_back();
    return s + "...";
}

Color avatarColor(int id) {
    const Color palette[5] = {BR_TEAL, BR_ACCENT, BR_GREEN, {88, 101, 242, 255}, BR_AMBER};
    return palette[((id % 5) + 5) % 5];
}

// ---------------------------------------------------------------------------
// Drawing primitives
// ---------------------------------------------------------------------------
void panel(Rectangle rect) {
    DrawRectangleRounded(R(rect.x, rect.y + 3, rect.width, rect.height),
                         rr(rect, 14), 12, Fade(BLACK, 0.045f));
    DrawRectangleRounded(rect, rr(rect, 14), 12, BR_WHITE);
    DrawRectangleRoundedLines(rect, rr(rect, 14), 12, BR_LINE);
}

bool button(Rectangle rect, const char* label, Color color = BR_ACCENT,
            int fontSize = 16, bool outline = false) {
    bool hover = pointIn(rect);
    if (outline) {
        DrawRectangleRounded(rect, 1.0f, 16, hover ? Fade(color, 0.08f) : BR_WHITE);
        DrawRectangleRoundedLines(rect, 1.0f, 16, color);
    } else {
        DrawRectangleRounded(rect, 1.0f, 16, hover ? Fade(color, 0.88f) : color);
    }
    int w = MeasureText(label, fontSize);
    DrawText(label, static_cast<int>(rect.x + (rect.width - w) / 2),
             static_cast<int>(rect.y + (rect.height - fontSize) / 2), fontSize,
             outline ? color : BR_WHITE);
    return clicked(rect);
}

bool ghostButton(Rectangle rect, const char* label, int fontSize = 15) {
    bool hover = pointIn(rect);
    DrawRectangleRounded(rect, 1.0f, 16, Fade(BR_WHITE, hover ? 0.24f : 0.14f));
    DrawRectangleRoundedLines(rect, 1.0f, 16, Fade(BR_WHITE, 0.55f));
    int w = MeasureText(label, fontSize);
    DrawText(label, static_cast<int>(rect.x + (rect.width - w) / 2),
             static_cast<int>(rect.y + (rect.height - fontSize) / 2), fontSize, BR_WHITE);
    return clicked(rect);
}

int pillWidth(const char* text) { return MeasureText(text, 12) + 32; }

void drawPill(float x, float y, const char* text, Color color) {
    Rectangle r = R(x, y, static_cast<float>(pillWidth(text)), 26);
    DrawRectangleRounded(r, 1.0f, 12, Fade(color, 0.14f));
    DrawCircle(static_cast<int>(x + 12), static_cast<int>(y + 13), 3, color);
    DrawText(text, static_cast<int>(x + 22), static_cast<int>(y + 7), 12, color);
}

void drawAvatar(float cx, float cy, float radius, const std::string& name, Color color) {
    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), radius, Fade(color, 0.16f));
    std::string ini = initials(name);
    int fs = static_cast<int>(radius * 0.8f);
    int w = MeasureText(ini.c_str(), fs);
    DrawText(ini.c_str(), static_cast<int>(cx - w / 2.0f),
             static_cast<int>(cy - fs / 2.0f), fs, color);
}

void drawMetric(Rectangle rect, const char* label, const std::string& value,
                const char* glyph, Color accent) {
    panel(rect);
    DrawRectangleRounded(R(rect.x, rect.y + 22, 5, rect.height - 44), 1.0f, 6, accent);
    Rectangle icon = R(rect.x + 24, rect.y + (rect.height - 52) / 2, 52, 52);
    DrawRectangleRounded(icon, 0.3f, 10, Fade(accent, 0.12f));
    int gw = MeasureText(glyph, 24);
    DrawText(glyph, static_cast<int>(icon.x + (icon.width - gw) / 2),
             static_cast<int>(icon.y + 14), 24, accent);
    DrawText(label, static_cast<int>(rect.x + 92), static_cast<int>(rect.y + 26), 13, BR_MUTED);
    DrawText(value.c_str(), static_cast<int>(rect.x + 92), static_cast<int>(rect.y + 46), 30, BR_INK);
}

void drawLogo(float x, float y) {
    DrawCircle(static_cast<int>(x + 22), static_cast<int>(y + 22), 22, BR_TEAL);
    DrawRectangleRounded(R(x + 18, y + 9, 8, 26), 0.4f, 4, BR_WHITE);
    DrawRectangleRounded(R(x + 9, y + 18, 26, 8), 0.4f, 4, BR_WHITE);
    DrawText("HMS", static_cast<int>(x + 56), static_cast<int>(y + 3), 24, BR_DARK);
    DrawText("Hospital Management", static_cast<int>(x + 56), static_cast<int>(y + 29), 11, BR_MUTED);
}

float colX(Rectangle r, float frac) { return r.x + 24 + frac * (r.width - 48); }

Rectangle tableFrame(Rectangle r, const std::vector<Col>& cols) {
    panel(r);
    for (const Col& c : cols)
        DrawText(c.label, static_cast<int>(colX(r, c.frac)), static_cast<int>(r.y + 17), 12, BR_MUTED);
    DrawLine(static_cast<int>(r.x + 1), static_cast<int>(r.y + 46),
             static_cast<int>(r.x + r.width - 1), static_cast<int>(r.y + 46), BR_LINE);
    return R(r.x + 1, r.y + 47, r.width - 2, r.height - 49);
}

void updateScroll(Rectangle body, int rows, float& scroll) {
    float maxScroll = std::max(0.0f, rows * ROW_H - body.height + 8.0f);
    if (pointIn(body)) scroll -= GetMouseWheelMove() * 50.0f;
    scroll = std::clamp(scroll, 0.0f, maxScroll);
}

// Draws the row background and returns the row's top y (or -1000 when hidden)
float rowStart(Rectangle body, int index, float scroll) {
    float y = body.y + index * ROW_H - scroll;
    if (y + ROW_H < body.y || y > body.y + body.height) return -1000.0f;
    Rectangle row = R(body.x, y, body.width, ROW_H);
    if (index % 2 == 1) DrawRectangleRec(row, BR_ZEBRA);
    if (pointIn(body) && pointIn(row)) DrawRectangleRec(row, Fade(BR_TEAL, 0.06f));
    return y;
}

void emptyState(Rectangle body, const char* message) {
    int w = MeasureText(message, 15);
    DrawText(message, static_cast<int>(body.x + (body.width - w) / 2),
             static_cast<int>(body.y + 60), 15, BR_MUTED);
}

int nextIndex(const std::vector<Rectangle>& rectangles) {
    for (std::size_t i = 0; i < rectangles.size(); ++i)
        if (CheckCollisionPointRec(GetMousePosition(), rectangles[i]))
            return static_cast<int>(i);
    return -1;
}

} // namespace

void runRaylibApp(HospitalSystem& hospital, bool demo) {
    InitWindow(1280, 800, "HMS - Hospital Management Dashboard");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetWindowMinSize(1000, 640);
    SetExitKey(KEY_NULL); // ESC closes dialogs instead of the app

    // Load a real TTF font (needs the window/GL context, so it happens here).
    // Best: drop Inter-Regular.ttf or Poppins-Regular.ttf into a "resources" folder.
    const char* fontPaths[] = {
        "resources/Inter-Regular.ttf",
        "resources/Poppins-Regular.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
    for (const char* path : fontPaths) {
        if (!FileExists(path)) continue;
        g_font = LoadFontEx(path, 64, nullptr, 0);
        if (g_font.texture.id != 0) {
            SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR);
            break;
        }
    }
    SetTargetFPS(60);

    View view = View::Dashboard;
    Form form = Form::None;
    std::array<std::string, 4> fields;
    int activeField = 0;
    std::string notification;
    bool notificationOk = true;
    float notificationTime = 0.0f;
    float scroll = 0.0f;
    std::string search;
    bool searchFocus = false;

    auto showNotification = [&](const std::string& message, bool ok) {
        notification = message;
        notificationOk = ok;
        notificationTime = 4.0f;
    };
    auto openForm = [&](Form f) {
        form = f;
        fields.fill("");
        activeField = 0;
        searchFocus = false;
    };
    auto closeForm = [&]() {
        form = Form::None;
        fields.fill("");
        activeField = 0;
    };
    auto goTo = [&](View v) {
        view = v;
        scroll = 0.0f;
        search.clear();
        searchFocus = false;
    };
    auto lookup = [&](const Appointment& item, std::string& patientName, std::string& doctorName) {
        patientName = "Unknown";
        doctorName = "Unknown";
        try {
            patientName = hospital.getPatient(item.getPatientId()).getName();
            doctorName = hospital.getDoctor(item.getDoctorId()).getName();
        } catch (const std::exception&) {}
    };

    while (!WindowShouldClose()) {
        // Scale the whole UI to the window (design size 1280x720).
        g_scale = std::clamp(std::min(static_cast<float>(GetScreenWidth()) / 1280.0f,
                                      static_cast<float>(GetScreenHeight()) / 720.0f),
                             0.7f, 3.0f);
        const float width = static_cast<float>(GetScreenWidth()) / g_scale;
        const float height = static_cast<float>(GetScreenHeight()) / g_scale;
        const float cw = width - MARGIN * 2;
        const bool formOpen = (form != Form::None);
        g_blocked = formOpen;
        if (notificationTime > 0.0f) notificationTime -= GetFrameTime();

        BeginDrawing();
        ClearBackground(BR_CANVAS);
        rlPushMatrix();
        rlScalef(g_scale, g_scale, 1.0f);

        // ------------------------------------------------------------------
        // Top header: logo, navigation tabs, call-to-action
        // ------------------------------------------------------------------
        DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(HEADER_H), BR_WHITE);
        DrawRectangle(0, static_cast<int>(HEADER_H), static_cast<int>(width), 1, BR_LINE);
        drawLogo(MARGIN, 14);

        struct NavItem { const char* label; View value; };
        const NavItem navItems[] = {
            {"Dashboard", View::Dashboard}, {"Patients", View::Patients},
            {"Doctors", View::Doctors},     {"Appointments", View::Appointments},
            {"Billing", View::Billing}};
        float navX = 300.0f;
        for (const NavItem& item : navItems) {
            int tw = MeasureText(item.label, 16);
            Rectangle rect = R(navX, 0, static_cast<float>(tw) + 36, HEADER_H);
            bool active = (view == item.value);
            bool hover = pointIn(rect);
            DrawText(item.label, static_cast<int>(navX + 18), 28, 16,
                     active ? BR_TEAL : (hover ? BR_INK : BR_MUTED));
            if (active)
                DrawRectangleRounded(R(navX + 12, HEADER_H - 4, static_cast<float>(tw) + 12, 4),
                                     1.0f, 6, BR_TEAL);
            if (clicked(rect)) goTo(item.value);
            navX += rect.width;
        }

        if (button(R(width - MARGIN - 190, 16, 190, 40), "Book appointment", BR_ACCENT, 15))
            openForm(Form::Appointment);
        if (width > 1180) {
            DrawText("Reception", static_cast<int>(width - MARGIN - 190 - 120), 22, 14, BR_INK);
            DrawText("Administrator", static_cast<int>(width - MARGIN - 190 - 120), 40, 11, BR_MUTED);
            drawAvatar(width - MARGIN - 190 - 148, 36, 18, "Reception Desk", BR_TEAL);
        }

        const float top = HEADER_H + 24.0f;

        // Shared widgets for list pages ------------------------------------
        auto pageHeader = [&](const char* title, const char* subtitle) {
            DrawText(title, static_cast<int>(MARGIN), static_cast<int>(top), 28, BR_INK);
            DrawText(subtitle, static_cast<int>(MARGIN), static_cast<int>(top + 36), 14, BR_MUTED);
        };
        auto searchBox = [&](float rightEdge) {
            Rectangle box = R(rightEdge - 280, top + 2, 280, 42);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) searchFocus = pointIn(box);
            if (searchFocus && !formOpen) {
                int key = GetCharPressed();
                while (key > 0) {
                    if (key >= 32 && key <= 126 && search.size() < 40)
                        search.push_back(static_cast<char>(key));
                    key = GetCharPressed();
                }
                if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !search.empty())
                    search.pop_back();
            }
            DrawRectangleRounded(box, 1.0f, 16, BR_WHITE);
            DrawRectangleRoundedLines(box, 1.0f, 16, searchFocus ? BR_TEAL : BR_LINE);
            DrawCircleLines(static_cast<int>(box.x + 24), static_cast<int>(box.y + 20), 6, BR_MUTED);
            DrawLine(static_cast<int>(box.x + 28), static_cast<int>(box.y + 25),
                     static_cast<int>(box.x + 33), static_cast<int>(box.y + 30), BR_MUTED);
            if (search.empty())
                DrawText("Search by name...", static_cast<int>(box.x + 44),
                         static_cast<int>(box.y + 14), 15, BR_MUTED);
            else
                DrawText(fit(search, 15, 210).c_str(), static_cast<int>(box.x + 44),
                         static_cast<int>(box.y + 14), 15, BR_INK);
            if (searchFocus && !formOpen && (static_cast<int>(GetTime() * 2) % 2 == 0)) {
                int tw = MeasureText(fit(search, 15, 210).c_str(), 15);
                DrawRectangle(static_cast<int>(box.x + 46 + tw), static_cast<int>(box.y + 12), 2, 18, BR_TEAL);
            }
        };

        // ------------------------------------------------------------------
        // DASHBOARD
        // ------------------------------------------------------------------
        if (view == View::Dashboard) {
            std::time_t now = std::time(nullptr);
            std::tm* lt = std::localtime(&now);
            int hour = lt ? lt->tm_hour : 9;
            const char* greeting = hour < 12 ? "Good morning" : (hour < 18 ? "Good afternoon" : "Good evening");

            // Hero banner
            Rectangle hero = R(MARGIN, top, cw, 170);
            DrawRectangleRounded(hero, rr(hero, 20), 16, BR_DARK);
            // Teal block on the right with the same corner radius as the hero,
            // so nothing pokes out of the rounded corners.
            Rectangle accentBlock = R(hero.x + hero.width * 0.62f, hero.y, hero.width * 0.38f, hero.height);
            DrawRectangleRounded(accentBlock, rr(accentBlock, 20), 16, Fade(BR_TEAL, 0.45f));
            float cx = accentBlock.x + accentBlock.width / 2, cy = hero.y + hero.height / 2;
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), 70, Fade(BR_WHITE, 0.14f));
            DrawRectangleRounded(R(cx - 16, cy - 50, 32, 100), 0.4f, 6, Fade(BR_WHITE, 0.20f));
            DrawRectangleRounded(R(cx - 50, cy - 16, 100, 32), 0.4f, 6, Fade(BR_WHITE, 0.20f));

            std::string hello = std::string(greeting) + ", Reception";
            DrawText(hello.c_str(), static_cast<int>(hero.x + 36), static_cast<int>(hero.y + 28), 32, BR_WHITE);
            DrawText(demo ? "Demo mode - fictional records are shown."
                          : "Live records are loaded from hms_data.txt.",
                     static_cast<int>(hero.x + 36), static_cast<int>(hero.y + 72), 15, Fade(BR_WHITE, 0.78f));
            if (button(R(hero.x + 36, hero.y + 108, 190, 42), "Book appointment", BR_ACCENT, 15))
                openForm(Form::Appointment);
            if (ghostButton(R(hero.x + 242, hero.y + 108, 140, 42), "Add patient"))
                openForm(Form::Patient);
            if (ghostButton(R(hero.x + 394, hero.y + 108, 140, 42), "Add doctor"))
                openForm(Form::Doctor);

            // Metric cards
            int activeAppointments = 0;
            for (const Appointment& item : hospital.getAppointments())
                if (!item.isCancelled()) ++activeAppointments;
            float my = hero.y + hero.height + 20;
            float cardW = (cw - 48) / 4.0f;
            drawMetric(R(MARGIN, my, cardW, 100), "Total patients",
                       textValue(static_cast<int>(hospital.getPatients().size())), "P", BR_TEAL);
            drawMetric(R(MARGIN + (cardW + 16), my, cardW, 100), "Doctors",
                       textValue(static_cast<int>(hospital.getDoctors().size())), "D", BR_GREEN);
            drawMetric(R(MARGIN + (cardW + 16) * 2, my, cardW, 100), "Active appointments",
                       textValue(activeAppointments), "A", BR_ACCENT);
            drawMetric(R(MARGIN + (cardW + 16) * 3, my, cardW, 100), "Bills",
                       textValue(static_cast<int>(hospital.getBills().size())), "B", BR_RED);

            // Lower panels
            float ly = my + 100 + 20;
            float lh = std::max(200.0f, height - ly - 28);
            float leftW = cw * 0.60f - 8;
            float rightW = cw - leftW - 16;
            Rectangle left = R(MARGIN, ly, leftW, lh);
            Rectangle right = R(MARGIN + leftW + 16, ly, rightW, lh);

            panel(left);
            DrawText("Upcoming appointments", static_cast<int>(left.x + 24), static_cast<int>(left.y + 22), 18, BR_INK);
            if (button(R(left.x + left.width - 112, left.y + 16, 88, 32), "View all", BR_TEAL, 13, true))
                goTo(View::Appointments);
            float y = left.y + 68;
            int shown = 0;
            for (const Appointment& item : hospital.getAppointments()) {
                if (y + 52 > left.y + left.height) break;
                std::string patientName, doctorName;
                lookup(item, patientName, doctorName);
                DrawLine(static_cast<int>(left.x + 24), static_cast<int>(y - 6),
                         static_cast<int>(left.x + left.width - 24), static_cast<int>(y - 6), BR_LINE);
                drawAvatar(left.x + 44, y + 22, 18, patientName, avatarColor(item.getPatientId()));
                DrawText(fit(patientName, 15, left.width * 0.30f).c_str(), static_cast<int>(left.x + 74),
                         static_cast<int>(y + 8), 15, BR_INK);
                DrawText(fit("with " + doctorName, 12, left.width * 0.30f).c_str(),
                         static_cast<int>(left.x + 74), static_cast<int>(y + 28), 12, BR_MUTED);
                DrawText(fit(item.getSlot(), 13, 130).c_str(), static_cast<int>(left.x + left.width * 0.50f),
                         static_cast<int>(y + 14), 13, BR_INK);
                const char* st = item.isCancelled() ? "Cancelled" : "Confirmed";
                drawPill(left.x + left.width - 24 - pillWidth(st), y + 10, st,
                         item.isCancelled() ? BR_RED : BR_GREEN);
                y += 54;
                ++shown;
            }
            if (shown == 0) DrawText("No appointments saved.", static_cast<int>(left.x + 24),
                                     static_cast<int>(left.y + 80), 14, BR_MUTED);

            panel(right);
            DrawText("Recent patients", static_cast<int>(right.x + 24), static_cast<int>(right.y + 22), 18, BR_INK);
            if (button(R(right.x + right.width - 112, right.y + 16, 88, 32), "View all", BR_TEAL, 13, true))
                goTo(View::Patients);
            y = right.y + 68;
            shown = 0;
            for (const Patient& patient : hospital.getPatients()) {
                if (y + 52 > right.y + right.height) break;
                DrawLine(static_cast<int>(right.x + 24), static_cast<int>(y - 6),
                         static_cast<int>(right.x + right.width - 24), static_cast<int>(y - 6), BR_LINE);
                drawAvatar(right.x + 44, y + 22, 18, patient.getName(), avatarColor(patient.getId()));
                DrawText(fit(patient.getName(), 15, right.width - 170).c_str(), static_cast<int>(right.x + 74),
                         static_cast<int>(y + 8), 15, BR_INK);
                std::string detail = "ID " + textValue(patient.getId()) + "  |  Age " + textValue(patient.getAge());
                DrawText(detail.c_str(), static_cast<int>(right.x + 74), static_cast<int>(y + 28), 12, BR_MUTED);
                y += 54;
                ++shown;
            }
            if (shown == 0) DrawText("No patients saved.", static_cast<int>(right.x + 24),
                                     static_cast<int>(right.y + 80), 14, BR_MUTED);

        // ------------------------------------------------------------------
        // PATIENTS
        // ------------------------------------------------------------------
        } else if (view == View::Patients) {
            pageHeader("Patients", "Patient records loaded from the HMS model");
            float rightEdge = width - MARGIN;
            if (button(R(rightEdge - 160, top + 2, 160, 42), "+ Add patient", BR_ACCENT, 15))
                openForm(Form::Patient);
            searchBox(rightEdge - 176);

            std::vector<Patient> list;
            for (const Patient& p : hospital.getPatients())
                if (matches(p.getName(), search) || matches(textValue(p.getId()), search)) list.push_back(p);

            std::vector<Col> cols = {{"ID", 0.0f}, {"PATIENT", 0.10f}, {"AGE", 0.58f}, {"MEDICAL RECORDS", 0.74f}};
            Rectangle body = tableFrame(R(MARGIN, top + 62, cw, height - top - 62 - 28), cols);
            updateScroll(body, static_cast<int>(list.size()), scroll);
            BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                             static_cast<int>(body.width), static_cast<int>(body.height));
            for (std::size_t i = 0; i < list.size(); ++i) {
                float y = rowStart(body, static_cast<int>(i), scroll);
                if (y < -500) continue;
                const Patient& p = list[i];
                int ty = static_cast<int>(y + 21);
                DrawText(("#" + textValue(p.getId())).c_str(), static_cast<int>(colX(body, 0.0f)), ty, 14, BR_MUTED);
                drawAvatar(colX(body, 0.10f) + 16, y + ROW_H / 2, 16, p.getName(), avatarColor(p.getId()));
                DrawText(fit(p.getName(), 14, (0.48f - 0.10f) * (body.width - 48) - 50).c_str(),
                         static_cast<int>(colX(body, 0.10f) + 44), ty, 14, BR_INK);
                DrawText(textValue(p.getAge()).c_str(), static_cast<int>(colX(body, 0.58f)), ty, 14, BR_INK);
                std::string rec = textValue(static_cast<int>(p.getRecords().size())) + " records";
                drawPill(colX(body, 0.74f), y + 15, rec.c_str(), BR_TEAL);
            }
            EndScissorMode();
            if (list.empty())
                emptyState(body, search.empty() ? "No patients in hms_data.txt." : "No patients match your search.");

        // ------------------------------------------------------------------
        // DOCTORS
        // ------------------------------------------------------------------
        } else if (view == View::Doctors) {
            pageHeader("Doctors", "Doctors and availability from the HMS model");
            float rightEdge = width - MARGIN;
            if (button(R(rightEdge - 160, top + 2, 160, 42), "+ Add doctor", BR_ACCENT, 15))
                openForm(Form::Doctor);
            searchBox(rightEdge - 176);

            std::vector<Doctor> list;
            for (const Doctor& d : hospital.getDoctors())
                if (matches(d.getName(), search) || matches(d.getSpecialization(), search)) list.push_back(d);

            std::vector<Col> cols = {{"ID", 0.0f}, {"DOCTOR", 0.10f}, {"SPECIALIZATION", 0.52f}, {"AVAILABILITY", 0.78f}};
            Rectangle body = tableFrame(R(MARGIN, top + 62, cw, height - top - 62 - 28), cols);
            updateScroll(body, static_cast<int>(list.size()), scroll);
            BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                             static_cast<int>(body.width), static_cast<int>(body.height));
            for (std::size_t i = 0; i < list.size(); ++i) {
                float y = rowStart(body, static_cast<int>(i), scroll);
                if (y < -500) continue;
                const Doctor& d = list[i];
                int ty = static_cast<int>(y + 21);
                DrawText(("#" + textValue(d.getId())).c_str(), static_cast<int>(colX(body, 0.0f)), ty, 14, BR_MUTED);
                drawAvatar(colX(body, 0.10f) + 16, y + ROW_H / 2, 16, d.getName(), avatarColor(d.getId()));
                DrawText(fit(d.getName(), 14, (0.50f - 0.10f) * (body.width - 48) - 50).c_str(),
                         static_cast<int>(colX(body, 0.10f) + 44), ty, 14, BR_INK);
                drawPill(colX(body, 0.52f), y + 15, fit(d.getSpecialization(), 12, 200).c_str(), BR_TEAL);
                drawPill(colX(body, 0.78f), y + 15, d.isAvailable() ? "Available" : "Unavailable",
                         d.isAvailable() ? BR_GREEN : BR_AMBER);
            }
            EndScissorMode();
            if (list.empty())
                emptyState(body, search.empty() ? "No doctors in hms_data.txt." : "No doctors match your search.");

        // ------------------------------------------------------------------
        // APPOINTMENTS
        // ------------------------------------------------------------------
        } else if (view == View::Appointments) {
            pageHeader("Appointments", "Appointments loaded from hms_data.txt");
            float rightEdge = width - MARGIN;
            if (button(R(rightEdge - 190, top + 2, 190, 42), "+ Add appointment", BR_ACCENT, 15))
                openForm(Form::Appointment);
            searchBox(rightEdge - 206);

            std::vector<Appointment> list;
            for (const Appointment& a : hospital.getAppointments()) {
                std::string p, d;
                lookup(a, p, d);
                if (matches(p, search) || matches(d, search)) list.push_back(a);
            }

            std::vector<Col> cols = {{"ID", 0.0f}, {"PATIENT", 0.09f}, {"DOCTOR", 0.36f}, {"DATE AND TIME", 0.62f}, {"STATUS", 0.83f}};
            Rectangle body = tableFrame(R(MARGIN, top + 62, cw, height - top - 62 - 28), cols);
            updateScroll(body, static_cast<int>(list.size()), scroll);
            BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                             static_cast<int>(body.width), static_cast<int>(body.height));
            for (std::size_t i = 0; i < list.size(); ++i) {
                float y = rowStart(body, static_cast<int>(i), scroll);
                if (y < -500) continue;
                const Appointment& a = list[i];
                std::string patientName, doctorName;
                lookup(a, patientName, doctorName);
                int ty = static_cast<int>(y + 21);
                float span = body.width - 48;
                DrawText(("#" + textValue(a.getId())).c_str(), static_cast<int>(colX(body, 0.0f)), ty, 14, BR_MUTED);
                drawAvatar(colX(body, 0.09f) + 16, y + ROW_H / 2, 16, patientName, avatarColor(a.getPatientId()));
                DrawText(fit(patientName, 14, (0.34f - 0.09f) * span - 50).c_str(),
                         static_cast<int>(colX(body, 0.09f) + 44), ty, 14, BR_INK);
                DrawText(fit(doctorName, 14, (0.60f - 0.36f) * span).c_str(),
                         static_cast<int>(colX(body, 0.36f)), ty, 14, BR_INK);
                DrawText(fit(a.getSlot(), 14, (0.81f - 0.62f) * span).c_str(),
                         static_cast<int>(colX(body, 0.62f)), ty, 14, BR_INK);
                drawPill(colX(body, 0.83f), y + 15, a.isCancelled() ? "Cancelled" : "Confirmed",
                         a.isCancelled() ? BR_RED : BR_GREEN);
            }
            EndScissorMode();
            if (list.empty())
                emptyState(body, search.empty() ? "No appointments in hms_data.txt." : "No appointments match your search.");

        // ------------------------------------------------------------------
        // BILLING
        // ------------------------------------------------------------------
        } else {
            pageHeader("Billing", "Bills loaded from the HMS model");

            std::int64_t totalAll = 0, totalPaid = 0, totalPending = 0;
            for (const Bill& b : hospital.getBills()) {
                std::int64_t t = static_cast<std::int64_t>(b.totalCents());
                totalAll += t;
                if (b.getPaidOn().empty()) totalPending += t; else totalPaid += t;
            }
            float sy = top + 62;
            float sw = (cw - 32) / 3.0f;
            drawMetric(R(MARGIN, sy, sw, 92), "Total billed", moneyText(totalAll), "$", BR_TEAL);
            drawMetric(R(MARGIN + sw + 16, sy, sw, 92), "Collected", moneyText(totalPaid), "+", BR_GREEN);
            drawMetric(R(MARGIN + (sw + 16) * 2, sy, sw, 92), "Pending", moneyText(totalPending), "!", BR_AMBER);

            std::vector<Col> cols = {{"BILL", 0.0f}, {"PATIENT", 0.10f}, {"SERVICE", 0.38f}, {"TOTAL", 0.66f}, {"STATUS", 0.84f}};
            float tableTop = sy + 92 + 20;
            Rectangle body = tableFrame(R(MARGIN, tableTop, cw, std::max(160.0f, height - tableTop - 28)), cols);
            int count = static_cast<int>(hospital.getBills().size());
            updateScroll(body, count, scroll);
            BeginScissorMode(static_cast<int>(body.x), static_cast<int>(body.y),
                             static_cast<int>(body.width), static_cast<int>(body.height));
            int i = 0;
            for (const Bill& bill : hospital.getBills()) {
                float y = rowStart(body, i, scroll);
                ++i;
                if (y < -500) continue;
                std::string patientName = "Patient " + textValue(bill.getPatientId());
                try { patientName = hospital.getPatient(bill.getPatientId()).getName(); }
                catch (const std::exception&) {}
                int ty = static_cast<int>(y + 21);
                float span = body.width - 48;
                DrawText(("#" + textValue(bill.getId())).c_str(), static_cast<int>(colX(body, 0.0f)), ty, 14, BR_MUTED);
                drawAvatar(colX(body, 0.10f) + 16, y + ROW_H / 2, 16, patientName, avatarColor(bill.getPatientId()));
                DrawText(fit(patientName, 14, (0.36f - 0.10f) * span - 50).c_str(),
                         static_cast<int>(colX(body, 0.10f) + 44), ty, 14, BR_INK);
                DrawText(fit(bill.getService(), 14, (0.64f - 0.38f) * span).c_str(),
                         static_cast<int>(colX(body, 0.38f)), ty, 14, BR_INK);
                DrawText(moneyText(bill.totalCents()).c_str(), static_cast<int>(colX(body, 0.66f)), ty, 14, BR_INK);
                bool paid = !bill.getPaidOn().empty();
                drawPill(colX(body, 0.84f), y + 15, paid ? "Paid" : "Pending", paid ? BR_GREEN : BR_AMBER);
            }
            EndScissorMode();
            if (count == 0) emptyState(body, "No bills in hms_data.txt.");
        }

        // ------------------------------------------------------------------
        // MODAL FORM
        // ------------------------------------------------------------------
        if (form != Form::None) {
            g_blocked = false; // the modal itself must respond to the mouse
            DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), Fade(BR_DARK, 0.55f));

            int count = form == Form::Appointment ? 4 : 2;
            float mh = 190.0f + count * 78.0f;
            Rectangle modal = R(width / 2 - 260, height / 2 - mh / 2, 520, mh);
            panel(modal);
            DrawRectangleRounded(R(modal.x, modal.y, modal.width, 6), 1.0f, 6, BR_TEAL);

            const char* title = form == Form::Patient ? "Add patient" :
                                form == Form::Doctor ? "Add doctor" : "Book appointment";
            const char* sub = form == Form::Patient ? "Register a new patient record" :
                              form == Form::Doctor ? "Add a doctor to the roster" :
                                                     "Schedule a visit for an existing patient";
            DrawText(title, static_cast<int>(modal.x + 28), static_cast<int>(modal.y + 28), 24, BR_INK);
            DrawText(sub, static_cast<int>(modal.x + 28), static_cast<int>(modal.y + 58), 13, BR_MUTED);

            Rectangle closeRect = R(modal.x + modal.width - 56, modal.y + 22, 32, 32);
            bool closeHover = pointIn(closeRect);
            DrawCircle(static_cast<int>(closeRect.x + 16), static_cast<int>(closeRect.y + 16), 16,
                       closeHover ? BR_LINE : BR_CANVAS);
            DrawLineEx({closeRect.x + 10, closeRect.y + 10}, {closeRect.x + 22, closeRect.y + 22}, 2, BR_MUTED);
            DrawLineEx({closeRect.x + 22, closeRect.y + 10}, {closeRect.x + 10, closeRect.y + 22}, 2, BR_MUTED);

            std::vector<Rectangle> fieldRects;
            for (int i = 0; i < count; ++i)
                fieldRects.push_back(R(modal.x + 28, modal.y + 118.0f + i * 78.0f, modal.width - 56, 46));

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                int hit = nextIndex(fieldRects);
                if (hit >= 0) activeField = hit;
            }
            int key = GetCharPressed();
            while (key > 0) {
                if (key >= 32 && key <= 126 && fields[activeField].size() < 64)
                    fields[activeField].push_back(static_cast<char>(key));
                key = GetCharPressed();
            }
            if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !fields[activeField].empty())
                fields[activeField].pop_back();
            if (IsKeyPressed(KEY_TAB)) activeField = (activeField + 1) % count;

            const char* labels[4] = {"", "", "", ""};
            const char* hints[4] = {"", "", "", ""};
            if (form == Form::Patient) {
                labels[0] = "Full name";       hints[0] = "e.g. Ayesha Khan";
                labels[1] = "Age";             hints[1] = "e.g. 34";
            } else if (form == Form::Doctor) {
                labels[0] = "Full name";       hints[0] = "e.g. Dr. Imran Ali";
                labels[1] = "Specialization";  hints[1] = "e.g. Cardiology";
            } else {
                labels[0] = "Patient ID";            hints[0] = "e.g. 1";
                labels[1] = "Doctor ID";             hints[1] = "e.g. 1";
                labels[2] = "Date (YYYY-MM-DD)";     hints[2] = "2026-12-25";
                labels[3] = "Time (HH:MM)";          hints[3] = "14:30";
            }

            for (int i = 0; i < count; ++i) {
                Rectangle rect = fieldRects[i];
                bool active = (i == activeField);
                DrawText(labels[i], static_cast<int>(rect.x), static_cast<int>(rect.y - 22), 13,
                         active ? BR_TEAL : BR_MUTED);
                DrawRectangleRounded(rect, rr(rect, 10), 8, active ? BR_WHITE : BR_ZEBRA);
                DrawRectangleRoundedLines(rect, rr(rect, 10), 8, active ? BR_TEAL : BR_LINE);
                if (fields[i].empty())
                    DrawText(hints[i], static_cast<int>(rect.x + 14), static_cast<int>(rect.y + 14), 16, Fade(BR_MUTED, 0.6f));
                else
                    DrawText(fields[i].c_str(), static_cast<int>(rect.x + 14), static_cast<int>(rect.y + 14), 16, BR_INK);
                if (active && (static_cast<int>(GetTime() * 2) % 2 == 0)) {
                    int tw = MeasureText(fields[i].c_str(), 16);
                    DrawRectangle(static_cast<int>(rect.x + 16 + tw), static_cast<int>(rect.y + 12), 2, 22, BR_TEAL);
                }
            }

            auto submit = [&]() {
                try {
                    if (form == Form::Patient) {
                        hospital.addPatient(Patient(hospital.nextPatientId(), fields[0], std::stoi(fields[1])));
                    } else if (form == Form::Doctor) {
                        hospital.addDoctor(Doctor(hospital.nextDoctorId(), fields[0], fields[1]));
                    } else {
                        std::string slot = fields[2] + " " + fields[3];
                        if (!isFutureSlot(slot))
                            throw std::invalid_argument("Choose a future slot.");
                        hospital.bookAppointment(Appointment(hospital.nextAppointmentId(),
                                                             std::stoi(fields[0]), std::stoi(fields[1]), slot));
                    }
                    if (!demo) hospital.saveData("hms_data.txt");
                    showNotification("Saved successfully", true);
                    closeForm();
                } catch (const std::exception& error) {
                    showNotification(error.what(), false);
                }
            };

            float by = modal.y + modal.height - 68;
            if (button(R(modal.x + 28, by, 140, 44), "Cancel", BR_MUTED, 15, true) ||
                clicked(closeRect) || IsKeyPressed(KEY_ESCAPE)) {
                closeForm();
            } else if (button(R(modal.x + modal.width - 28 - 170, by, 170, 44), "Save", BR_TEAL, 15) ||
                       IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                submit();
            }
        }

        // ------------------------------------------------------------------
        // Toast notification
        // ------------------------------------------------------------------
        if (notificationTime > 0.0f) {
            int tw = MeasureText(notification.c_str(), 14);
            float toastW = static_cast<float>(tw) + 64;
            Rectangle toast = R(width - toastW - 28, height - 76, toastW, 48);
            Color c = notificationOk ? BR_GREEN : BR_RED;
            DrawRectangleRounded(R(toast.x, toast.y + 3, toast.width, toast.height), 0.3f, 10, Fade(BLACK, 0.08f));
            DrawRectangleRounded(toast, 0.3f, 10, BR_DARK);
            DrawRectangleRounded(R(toast.x, toast.y, 6, toast.height), 1.0f, 4, c);
            DrawCircle(static_cast<int>(toast.x + 28), static_cast<int>(toast.y + 24), 5, c);
            DrawText(notification.c_str(), static_cast<int>(toast.x + 44), static_cast<int>(toast.y + 17), 14, BR_WHITE);
        }

        rlPopMatrix();
        EndDrawing();
    }

    if (g_font.texture.id != 0) UnloadFont(g_font);
    CloseWindow();
}