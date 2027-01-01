// The port's own menu, drawn over the picture of the game (640 x 400 dots, RGB565). Knows nothing about what the lines do.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct Row {
    std::string label, value, help;
    std::function<void(int direction)> change = {};   // left, right
    std::function<void()> press = {};             // Enter, click
    std::function<void(long)> type = {};              // digits on the keyboard, a list of digits ends with Enter
    enum Look { Plain, Heading, Faint, Warning } look = Plain;
    bool usable() const { return change || press; }
};
struct Tab { std::string title; std::function<std::vector<Row>()> rows; };

enum class MenuKey { Digit0, Digit9 = 9, Erase, Up, Down, Left, Right, NextTab, LastTab, Enter, Close, First, Last };

class Menu {
public:
    std::vector<Tab> tabs;
    bool open = false;
    std::function<void()> close;                 // instead of just closing with Esc: a page may have a page above it
    void show() { open = true; refresh(); }
    void key(MenuKey, int times = 1);         // times: change by so many steps
    void pointer(int x, int y);
    void click(bool right);
    void wheel(int lines);
    std::function<void()> left;                  // another tab is chosen
    void say(const std::string &text) { said_ = text; }   // at the bottom, until the next key
    void choose(int row) { at_ = row; }
    void shut() { finishTyping(true); if (left) left(); open = false; }   // at once, from every page
    void refresh();
    void draw(uint16_t *dots);
    int tab() const { return tab_; }
    // 16 bytes, one for each line of an 8 dot wide letter
    const uint8_t *(*letter)(char) = nullptr;
private:
    std::vector<Row> rows_;
    std::string said_, typed_;
    bool finishTyping(bool keep);
    int tab_ = 0, at_ = 0, top_ = 0, x_ = 320, y_ = 200;
    int rowAt(int x, int y) const;
    void move(int by);
    void select(int tab);
    void act(int direction, bool press, int times = 1);
};
