#include "menu.h"
#include <algorithm>
#include <cstdlib>

namespace {
constexpr int Width = 640, Height = 400;
constexpr int Left = 72, Top = 26, Right = 568, Bottom = 374;
constexpr int RowTop = Top + 58, RowHeight = 18, Visible = 12, ValueX = Left + 290, HelpY = Bottom - 55;
constexpr uint16_t rgb(int r, int g, int b) { return uint16_t(r >> 3 << 11 | g >> 2 << 5 | b >> 3); }
constexpr uint16_t Paper = rgb(16, 20, 44), Bar = rgb(52, 64, 128), Edge = rgb(168, 152, 104), Ink = rgb(232, 232, 224), Dim = rgb(136, 140, 160),
    Gold = rgb(248, 216, 120), Red = rgb(248, 120, 96), Shade = rgb(4, 4, 12), Title = rgb(30, 36, 76);

void fill(uint16_t *d, int x0, int y0, int x1, int y1, uint16_t c) {
    for (int y = std::max(y0, 0); y < std::min(y1, Height); y++) std::fill(d + y * Width + std::max(x0, 0), d + y * Width + std::min(x1, Width), c);
}
void frame(uint16_t *d, int x0, int y0, int x1, int y1, uint16_t c) {
    fill(d, x0, y0, x1, y0 + 1, c); fill(d, x0, y1 - 1, x1, y1, c); fill(d, x0, y0, x0 + 1, y1, c); fill(d, x1 - 1, y0, x1, y1, c);
}
}

static int arrowX(const std::string &value) { return ValueX + 8 * std::max(6, int(std::min<std::size_t>(value.size(), 22))) + 6; }
static int tabWidth(const Tab &t) { return int(t.title.size()) * 8 + 13; }

int Menu::rowAt(int x, int y) const {
    if (x < Left + 8 || x >= Right - 8 || y < RowTop) return -1;
    const int r = (y - RowTop) / RowHeight;
    return r < Visible && top_ + r < int(rows_.size()) ? top_ + r : -1;
}

void Menu::refresh() {
    rows_ = tabs[tab_].rows();
    at_ = std::clamp(at_, 0, std::max(0, int(rows_.size()) - 1));
    if (!rows_.empty() && !rows_[at_].usable()) {
        const auto usable = [this](int i) { return rows_[i].usable(); };
        for (int d = 1; d < int(rows_.size()); d++) {
            if (at_ + d < int(rows_.size()) && usable(at_ + d)) { at_ += d; break; }
            if (at_ - d >= 0 && usable(at_ - d)) { at_ -= d; break; }
        }
    }
    top_ = std::clamp(top_, std::max(0, at_ - Visible + 1), at_);
    if (at_ < Visible && top_ > 0 && at_ <= 1) top_ = 0;     // headings above the first line
    top_ = std::min(top_, std::max(0, int(rows_.size()) - Visible));
}

void Menu::move(int by) {
    const int n = int(rows_.size());
    for (int i = at_ + by; i >= 0 && i < n; i += by) if (rows_[i].usable()) { at_ = i; break; }
    refresh();
}
void Menu::select(int t) { typed_.clear(); if (left) left(); tab_ = (t + int(tabs.size())) % int(tabs.size()); at_ = top_ = 0; refresh(); }

bool Menu::finishTyping(bool keep) {
    if (typed_.empty()) return false;
    const std::string t = typed_;
    typed_.clear();
    if (keep && at_ < int(rows_.size()) && rows_[at_].type) { const auto f = rows_[at_].type; f(std::strtol(t.c_str(), nullptr, 10)); }
    refresh();
    return true;
}

void Menu::act(int direction, bool press, int times) {
    if (at_ >= int(rows_.size())) return;
    const Row r = rows_[at_];                 // a copy: the list may be made anew meanwhile
    if (press && r.press) r.press();
    else if (r.change) for (; times > 0 && open; times--) r.change(direction);
    if (open) refresh();
}

void Menu::key(MenuKey k, int times) {
    said_.clear();
    if (k <= MenuKey::Digit9) {
        if (at_ < int(rows_.size()) && rows_[at_].type && typed_.size() < 8) typed_ += char('0' + int(k));
        return;
    }
    if (k == MenuKey::Erase) { if (!typed_.empty()) typed_.pop_back(); return; }
    if (finishTyping(k != MenuKey::Close) && (k == MenuKey::Close || k == MenuKey::Enter)) return;
    switch (k) {
    case MenuKey::Up: return move(-1);
    case MenuKey::Down: return move(1);
    case MenuKey::First: at_ = 0; return refresh();
    case MenuKey::Last: at_ = int(rows_.size()) - 1; return refresh();
    case MenuKey::Left: return act(-1, false, times);
    case MenuKey::Right: return act(1, false, times);
    case MenuKey::Enter: return act(1, true);
    case MenuKey::NextTab: return select(tab_ + 1);
    case MenuKey::LastTab: return select(tab_ - 1);
    case MenuKey::Close: if (close) close(); else open = false; return;
    default: return;
    }
}

void Menu::pointer(int x, int y) {
    if (x == x_ && y == y_) return;
    x_ = x; y_ = y;
    if (!typed_.empty()) return;
    const int r = rowAt(x, y);
    if (r >= 0 && rows_[r].usable()) at_ = r;
}
void Menu::wheel(int lines) {
    top_ = std::clamp(top_ - lines, 0, std::max(0, int(rows_.size()) - Visible));
    at_ = std::clamp(at_, top_, std::min(top_ + Visible, int(rows_.size())) - 1);
    if (const int r = rowAt(x_, y_); r >= 0 && rows_[r].usable()) at_ = r;
}
void Menu::click(bool right) {
    said_.clear();
    finishTyping(true);
    if (x_ < Left || x_ >= Right || y_ < Top || y_ >= Bottom) { open = false; return; }
    if (y_ >= Top + 26 && y_ < Top + 48) {
        int x = Left + 8;
        for (int i = 0; i < int(tabs.size()); i++) { const int w = tabWidth(tabs[i]); if (x_ >= x && x_ < x + w) return select(i); x += w; }
    }
    if (y_ < Top + 22 && x_ >= Right - 28) { open = false; return; }
    const int r = rowAt(x_, y_);
    if (r < 0 || !rows_[r].usable()) return;
    at_ = r;
    if (rows_[r].change && x_ >= ValueX - 18 && x_ < ValueX) return act(-1, false);
    if (rows_[r].change && x_ >= arrowX(rows_[r].value) - 6 && x_ < arrowX(rows_[r].value) + 14) return act(1, false);
    act(right ? -1 : 1, !right);
}

void Menu::draw(uint16_t *d) {
    refresh();
    auto text = [&](int x, int y, const std::string &s, uint16_t c, int most = 99) {
        for (int i = 0; i < int(s.size()) && i < most; i++, x += 8) {
            const uint8_t *g = letter ? letter(s[i] >= 0x20 && s[i] < 0x7F ? s[i] : '?') : nullptr;
            for (int l = 0; g && l < 16; l++) for (int b = 0; b < 8; b++)
                if (g[l] >> (7 - b) & 1 && x + b < Width && y + l < Height && x + b >= 0) d[(y + l) * Width + x + b] = c;
        }
    };
    for (int i = 0; i < Width * Height; i++) d[i] = d[i] >> 1 & 0x7BEF;      // the game, darker
    fill(d, Left + 6, Top + 6, Right + 6, Bottom + 6, Shade);
    fill(d, Left, Top, Right, Bottom, Paper);
    fill(d, Left, Top, Right, Top + 22, Title);
    frame(d, Left, Top, Right, Bottom, Edge);
    frame(d, Left + 2, Top + 2, Right - 2, Bottom - 2, rgb(88, 80, 56));
    text(Left + 12, Top + 4, "Brandish 3 - settings", Gold);
    text(Right - 20, Top + 4, "x", Ink);

    int x = Left + 8;
    for (int i = 0; i < int(tabs.size()); i++) {
        const int w = tabWidth(tabs[i]);
        if (i == tab_) fill(d, x, Top + 26, x + w - 2, Top + 46, Bar);
        text(x + 6, Top + 28, tabs[i].title, i == tab_ ? Gold : Dim);
        x += w;
    }
    fill(d, Left + 8, Top + 47, Right - 8, Top + 48, Edge);

    for (int i = 0; i < Visible && top_ + i < int(rows_.size()); i++) {
        const Row &r = rows_[top_ + i];
        const int y = RowTop + i * RowHeight;
        const bool here = top_ + i == at_ && r.usable();
        if (here) fill(d, Left + 8, y, Right - 8, y + RowHeight, Bar);
        const uint16_t c = r.look == Row::Heading ? Gold : r.look == Row::Warning ? Red : r.look == Row::Faint ? Dim : Ink;
        text(Left + 16, y + 1, r.label, c, r.value.empty() && !r.change ? 58 : 32);
        if (r.change) text(ValueX - 14, y + 1, "<", here ? Gold : Dim);
        text(ValueX, y + 1, here && !typed_.empty() ? typed_ + "_" : r.value, r.look == Row::Plain && here ? Gold : c, 22);
        if (r.change) text(arrowX(r.value), y + 1, ">", here ? Gold : Dim);
    }
    if (int(rows_.size()) > Visible) {        // where in the list
        const int all = Visible * RowHeight, h = std::max(12, all * Visible / int(rows_.size())), y = RowTop + (all - h) * top_ / (int(rows_.size()) - Visible);
        fill(d, Right - 7, RowTop, Right - 4, RowTop + all, Title);
        fill(d, Right - 7, y, Right - 4, y + h, Edge);
    }

    fill(d, Left + 8, HelpY - 4, Right - 8, HelpY - 3, Edge);
    std::string help = !said_.empty() ? said_ : at_ < int(rows_.size()) ? rows_[at_].help : "";
    for (int line = 0; line < 2 && !help.empty(); line++) {   // two lines, broken between words
        std::size_t n = help.size();
        if (n > 59) { n = help.rfind(' ', 59); if (n == std::string::npos) n = 59; }
        text(Left + 12, HelpY + line * 16, help.substr(0, n), said_.empty() ? Ink : Gold);
        help.erase(0, n + 1);
    }
    text(Left + 12, Bottom - 17, "Arrows: choose, change   Tab: next page   Esc: back to game", Dim);

    static const char *const arrow[] = {"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.....####", "#..#..#", "#.# #..#", "##  #..#", "#    #..#", "     ##"};
    for (int l = 0; l < 16; l++) for (int c = 0; arrow[l][c]; c++) {
        const int px = x_ + c, py = y_ + l;
        if (arrow[l][c] != ' ' && px >= 0 && py >= 0 && px < Width && py < Height) d[py * Width + px] = arrow[l][c] == '#' ? 0 : 0xFFFF;
    }
}
