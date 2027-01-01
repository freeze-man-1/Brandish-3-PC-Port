#pragma once
#include "film.h"

namespace films {

class Opening : public Film {
public:
    using Film::Film;
    static constexpr int Scenes = 23;
    // The original's routine of each scene; the bridge can go over to it before a scene.
    static const u16 sceneEntries[Scenes];
    bool scene(int number);                        // false: the endings were asked for instead (keys held at the start)

private:
    // the rolling story
    bool rollingStory();
    void prepareStars();
    void rollStory();
    void rollTowns();
    void clearRollBlock();
    bool newRollText(bool sky);
    void drawRoll(bool sky);
    void copyRoll(Screen::Plane, u16 block, bool sky);
    void cueAction();
    void movePlanePart(u16 fromBlock, u16 apart, Screen::Plane, bool lowerHalf);

    void title();
    void titleMoves();
    void showTitleLines(Changes &, u8 frames);
    void townsOfThePast();
    void lastWords();

    void fallingView();
    void drawView(u16 block, u16 at);
    void drawTwoLines(u16 from, u16 at);
    void drawFrameLines();
    void line(int x, int y, int toX, int toY);
    void coverStrip(u16 table);

    void fourPictures();
    void drawTallPicture(u16 from);
    void slideUp(u8 mode);
    void wings();
    void threePictures();
    void theyMeet();
    void redFlash();
    void closeEyes();
    void battle();
    void drawBattle(u16 block);
    void afterBattle();
    void twoFaces();
    void whiteFlash();
    void changeOnePlane(Changes &, u8 frames);
    void sideways();
    void tunnel();
    void drawTunnel();
    void copyTunnel();
    void drawCentre(const u8 *from);
    void threeWindows();
    void downfall();
    void quietPicture();
    void longFall();
    void joinedHalves();
    void lastPicture();
};
}
