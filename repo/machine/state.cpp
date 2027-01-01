#include "state.h"
#include "memory.h"
#include "b3game.h"
#include <algorithm>
#include <cstddef>
#include <type_traits>

namespace state {
Now &now() { static Now one; return one; }

using memory::saved::FloorAt;
static_assert(offsetof(Floor, squaresSeen) == 0x80 && offsetof(Floor, ground) == memory::saved::Ground - FloorAt && offsetof(Floor, name) == memory::saved::FloorName - FloorAt &&
              offsetof(Floor, land) == 0x992 && offsetof(Floor, waterPace) == 0x998 && offsetof(Floor, borderHigh) == Floor::Bytes - 1 && std::is_standard_layout_v<Floor>);

static_assert(sizeof(Items::own) == memory::saved::OwnEnd - memory::LeftHand && sizeof(Items::Store) == 0x97 && sizeof(Items::Field) == 0x120 && sizeof(Items::Shelves) == 0x114 && sizeof(Items::Hand) == 12);

static_assert(sizeof(Creature) == memory::CreatureSize && sizeof(Hero) == memory::LeftHand - memory::HeroRecord && sizeof(Story) == memory::saved::StoreCount - memory::SavedTime && memory::Creatures == 0x0BD2 && offsetof(Story, gold) == memory::Gold - memory::SavedTime &&
              offsetof(Story, visited) == memory::VisitedMaps - memory::SavedTime && offsetof(Hero, options) == memory::Options - memory::HeroRecord && offsetof(Hero, fury) == memory::Fury - memory::HeroRecord);

namespace {
// calls each(address, piece, bytes) for the pieces that go on without a gap
template <class N, class Each> void pieces(N &n, Each each) {
    namespace at = memory::saved;
    const auto some = [&](u16 address, auto &piece, std::size_t bytes) { each(address, reinterpret_cast<std::conditional_t<std::is_const_v<N>, const u8, u8> *>(&piece), bytes); };
    const auto one = [&](u16 address, auto &piece) { some(address, piece, sizeof piece); };
    one(memory::Creatures, n.creatures); one(memory::HeroRecord, n.hero); one(memory::SavedTime, n.story);
    one(memory::LeftHand, n.items.own); one(at::GroundItems, n.items.field); some(FloorAt, n.floor, Floor::Bytes);
    one(at::StoreCount, n.items.store); one(at::Goods, n.items.shelves); one(at::Carried, n.items.hand); one(at::BoxSeen, n.items.boxSeen);
}
// calls each(address, field, bytes) for the single ones
template <class N, class Each> void places(N &n, Each each) {
    namespace at = memory::saved;
    const auto one = [&](u16 address, auto &field) { each(address, reinterpret_cast<std::conditional_t<std::is_const_v<N>, const u8, u8> *>(&field), sizeof field); };
    auto &p = n.panel;
    one(at::SeenLife, p.life); one(at::SeenMostLife, p.mostLife); one(at::SeenMagic, p.magic); one(at::SeenMostMagic, p.mostMagic);
    one(at::SeenStrength, p.strength); one(at::SeenIntellect, p.intellect); one(at::SeenResist, p.resist); one(at::SeenLevel, p.level);
    one(at::StrengthLook, p.strengthLook); one(at::LifeLook, p.lifeLook);
    one(at::Target, p.target); one(at::TargetFrames, p.targetFrames); one(at::NextTarget, p.nextTarget); one(at::TargetLife, p.targetLife); one(at::TargetMost, p.targetMost);
    one(at::GaugeInk, p.ink); one(at::GaugeEmpty, p.empty); one(at::GaugeInkEdge, p.inkEdge); one(at::GaugeEmptyEdge, p.emptyEdge);
    one(at::CountInk, p.countInk); one(at::CountShade, p.countShade); one(at::SeenSlots, p.things); one(at::ButtonMode, p.button);
    auto &s = n.shop;
    one(at::Portrait, s.record.portrait); one(at::ShopName, s.record.name); one(at::ShopTalk, s.record.talk);
    one(at::GameText, s.record.texts); one(at::ShopModes, s.record.modes); one(at::GoodsCount, s.record.goods);
    one(at::ShopNumber, s.number); one(at::MusicOfShop, s.music); one(at::MusicOutside, s.musicOutside); one(at::OutsideShop, s.outside);
    one(at::ShopMode, s.mode); one(at::ShopBoxOpen, s.openBox); one(at::Talked, s.talked); one(at::Marked, s.marked); one(at::FirstShown, s.firstShown);
    one(at::ShelfList, s.list); one(at::HereList, s.listHere); one(at::ThereList, s.listThere);
    one(at::ShelfCount, s.count); one(at::HereCount, s.countHere); one(at::ThereCount, s.countThere);
    one(at::SeenShelf, s.shelf); one(at::KeptBag, s.bag);
    auto &c = n.course;
    one(memory::TextColour, c.textColour); one(memory::SmallInk, c.smallInk); one(memory::SmallShade, c.smallShade); one(memory::MessageLine, c.messageLine);
    one(memory::MessageColumn, c.messageColumn); one(memory::MessageScroll, c.messageScroll); one(memory::LastColour, c.lastColour); one(memory::MessageOver, c.messageOver);
    one(memory::TalkAt, c.talkAt); one(memory::TalkLine, c.talkLine); one(memory::TalkColumn, c.talkColumn); one(memory::TalkFull, c.talkFull);
    one(memory::TalkLinesFree, c.talkLinesFree); one(memory::Dashes, c.dashes); one(memory::TextEnd, c.textEnd); one(memory::NarrationAt, c.narrationAt);
    one(memory::NarrationDown, c.narrationDown); one(memory::Tick, c.tick); one(memory::ListChosen, c.listChosen); one(memory::ListNumber, c.listNumber);
    one(memory::SwingWeapon, c.swingWeapon); one(memory::SwingExtra, c.swingExtra); one(memory::ShownLeft, c.shownLeft); one(memory::ShownRight, c.shownRight);
    one(memory::ShownDefence, c.shownDefence); one(memory::RevivalRing, c.revivalRing); one(memory::Dying, c.dying); one(memory::NoRestart, c.noRestart);
    one(memory::HeroMoved, c.heroMoved); one(memory::HeroStill, c.heroStill); one(memory::StepHeld, c.stepHeld); one(memory::Ghost, c.ghost); one(memory::WindowOpen, c.windowOpen);
    one(memory::Asleep, c.asleep); one(memory::SnoreCount, c.snoreCount); one(memory::SnorePace, c.snorePace); one(memory::PictureBefore, c.pictureBefore);
    one(memory::Turning, c.turning); one(memory::Struggles, c.struggles); one(memory::Snare, c.snare); one(memory::StairsPlace, c.stairsPlace);
    one(memory::StairsFacing, c.stairsFacing); one(memory::StairsMap, c.stairsMap); one(memory::StairsTaken, c.stairsTaken); one(memory::PlayTime, c.playTime);
    one(memory::StepsTaken, c.stepsTaken); one(memory::Kills, c.kills); one(memory::Deaths, c.deaths); one(memory::ClockUnused, c.clockUnused);
    one(memory::MusicBefore, c.musicBefore); one(memory::MusicOfScene, c.musicOfScene); one(memory::LoadedByScroll, c.loadedByScroll); one(memory::FightStyle, c.fightStyle);
    one(memory::Swing, c.swing); one(memory::EquipmentChanged, c.equipmentChanged); one(memory::Wear, c.wear); one(memory::Outcome, c.outcome);
    one(memory::KeepWeapon, c.keepWeapon); one(memory::Thrown, c.thrown); one(memory::ShapeSizes, c.shapeSizes); one(memory::LettersLoaded, c.lettersLoaded);
    one(memory::MonstersLoaded, c.monstersLoaded); one(memory::AreaNumber, c.areaNumber); one(memory::HeroShapes, c.heroShapes); one(memory::ShapesC, c.shapesC);
    one(memory::ShapesB, c.shapesB); one(memory::ShapesA, c.shapesA); one(memory::LandLoaded, c.landLoaded); one(memory::SpaceHeld, c.spaceHeld);
    one(memory::DamageRules, c.damageRules); one(memory::WallsEnd, c.wallsEnd); one(memory::WalkHeight, c.walkHeight); one(memory::FlyHeight, c.flyHeight);
    one(memory::Doors, c.doors); one(memory::SquareBefore, c.squareBefore); one(memory::Plate, c.plate); one(memory::ViewCorner, c.viewCorner); one(memory::NewTiles, c.newTiles);
    one(memory::Blend, c.blend); one(memory::PictureHeld, c.pictureHeld); one(memory::SleepShown, c.sleepShown); one(memory::TileRowStep, c.tileRowStep);
    one(memory::WaterTiles, c.waterTiles); one(memory::WaterPhase, c.waterPhase); one(memory::WaterWait, c.waterWait); one(memory::WayQueueIn, c.wayQueueIn);
    one(memory::WayQueueOut, c.wayQueueOut); one(memory::WayQueued, c.wayQueued); one(memory::Way, c.way); one(memory::WayLegs, c.wayLegs); one(memory::OnHisWay, c.onHisWay);
    one(memory::TrapsAs, c.trapsAs); one(memory::WayStruck, c.wayStruck); one(memory::Side, c.side); one(memory::MessageBlink, c.messageBlink); one(memory::MapRedraw, c.mapRedraw);
    one(memory::MapUnder, c.mapUnder); one(memory::MapFacing, c.mapFacing); one(memory::MarkerMode, c.markerMode); one(memory::MarkerShown, c.markerShown);
    one(memory::MarkerShownBig, c.markerShownBig); one(memory::MapCorner, c.mapCorner); one(memory::GameNumber, c.gameNumber); one(memory::Refused, c.refused);
    one(memory::Trap, c.trap); one(memory::CurtainStep, c.curtainStep); one(memory::CurtainOpens, c.curtainOpens); one(memory::CurtainPace, c.curtainPace);
    one(memory::CurtainWait, c.curtainWait); one(memory::CurtainCharacter, c.curtainCharacter); one(memory::Random, c.random); one(memory::Tinted, c.tinted);
    one(memory::TintedBefore, c.tintedBefore); one(memory::OverlayOn, c.overlayOn); one(memory::PauseSteps, c.pauseSteps); one(memory::HeroFlies, c.heroFlies);
    one(memory::Looker, c.looker); one(memory::AheadTile, c.aheadTile); one(memory::AheadCell, c.aheadCell); one(memory::AheadCreature, c.aheadCreature);
    one(memory::AheadItem, c.aheadItem); one(memory::AheadThing, c.aheadThing); one(memory::Pushed, c.pushed); one(memory::AheadPlace, c.aheadPlace);
    one(memory::AheadSquare, c.aheadSquare); one(memory::Power, c.power); one(memory::VictimLevel, c.victimLevel); one(memory::SheetItem, c.sheetItem);
    one(memory::SheetSlot, c.sheetSlot); one(memory::Combo, c.combo); one(memory::Dodge, c.dodge); one(memory::Scene, c.scene); one(memory::Saved, c.saved);
    one(memory::Price, c.price); one(memory::UsesBefore, c.usesBefore); one(memory::NewUses, c.newUses);
}
template <class N, class Each> void common(N &n, Each each) {
    const auto one = [&](u16 address, auto &field) { each(address, reinterpret_cast<std::conditional_t<std::is_const_v<N>, const u8, u8> *>(&field), sizeof field); };
    auto &c = n.console;
    one(memory::PointerUnder, c.pointerUnder); one(memory::NextPointerUnder, c.nextPointerUnder); one(memory::PointerLimits, c.pointerLimits);
    one(memory::PointerHidden, c.pointerHidden); one(memory::Buttons, c.buttons); one(memory::ButtonsBefore, c.buttonsBefore); one(memory::PointerX, c.pointerX);
    one(memory::PointerY, c.pointerY); one(memory::ShownX, c.shownX); one(memory::ShownY, c.shownY); one(memory::NextX, c.nextX); one(memory::NextY, c.nextY);
    one(memory::ReadArea, c.readArea); one(memory::ReadX, c.readX); one(memory::ReadY, c.readY); one(memory::Flipping, c.flipping); one(memory::PointerLeft, c.pointerLeft);
    one(memory::Hurried, c.hurried); one(memory::SmallFrames, c.smallFrames); one(memory::PointerShape, c.pointerShape); one(memory::FrameTimer, c.frameTimer);
    one(memory::MessageFrames, c.messageFrames); one(memory::FrameCounter, c.frameCounter); one(memory::OnePageOnly, c.onePageOnly); one(memory::Timers, c.timers);
    one(memory::LetterPause, c.letterPause); one(memory::Counter, c.counter); one(memory::StepTimer, c.stepTimer); one(memory::WalkCounter, c.walkCounter);
    one(memory::MessageStays, c.messageStays); one(memory::Brightness, c.brightness); one(memory::Blink, c.blink); one(memory::FadeStep, c.fadeStep);
    one(memory::CrossFade, c.crossFade); one(memory::ColoursChanged, c.coloursChanged); one(memory::FadeTo, c.fadeTo); one(memory::CyclePlace, c.cyclePlace);
    one(memory::CycleOff, c.cycleOff); one(memory::AllColours, c.allColours); one(memory::ColourSteps, c.colourSteps); one(memory::PageDrawn, c.pageDrawn);
    one(memory::PageShown, c.pageShown);
}
// Where each byte of the data segment is now: so many bytes into Now, None if it is still in the data.
constexpr u16 None = 0xFFFF;
static_assert(sizeof(Now) < None);
const u16 *whereNow() {
    static u16 table[0x10000];
    static const bool made = [] {
        for (u16 &n : table) n = None;
        static const Now one;
        const u8 *const from = reinterpret_cast<const u8 *>(&one);
        const auto put = [&](u16 at, const u8 *own, std::size_t n) { for (std::size_t i = 0; i < n; i++) table[at + i] = u16(own + i - from); };
        places(one, put); common(one, put); pieces(one, put);
        return true;
    }();
    return made ? table : nullptr;
}
}
void Now::keep(u8 *data) const {
    const auto put = [=](u16 at, const u8 *own, std::size_t n) { std::memcpy(data + at, own, n); };
    if (here) { pieces(*this, put); places(*this, put); }
    common(*this, put);
}
void Now::bring(const u8 *data) {
    const auto take = [=](u16 at, u8 *own, std::size_t n) { std::memcpy(own, data + at, n); };
    pieces(*this, take);
    places(*this, take);
    common(*this, take);
}
void Now::keep(u8 *data, unsigned from, unsigned bytes) const {
    pieces(*this, [=](u16 at, const u8 *own, std::size_t n) {
        const unsigned first = std::max<unsigned>(at, from), end = std::min<unsigned>(unsigned(at + n), from + bytes);
        if (first < end) std::memcpy(data + first, own + (first - at), end - first);
    });
}
void Now::bring(const u8 *data, unsigned from, unsigned bytes) {
    pieces(*this, [=](u16 at, u8 *own, std::size_t n) {
        const unsigned first = std::max<unsigned>(at, from), end = std::min<unsigned>(unsigned(at + n), from + bytes);
        if (first < end) std::memcpy(own + (first - at), data + first, end - first);
    });
}
u8 *Now::find(u8 *data, u16 at) {
    static const u16 *const table = whereNow();
    u8 *const own = reinterpret_cast<u8 *>(this);
    const u16 n = table[at];
    return n != None && (here || own + n >= reinterpret_cast<u8 *>(&console)) ? own + n : data + at;
}
u16 Now::address(const u8 *data, const void *p) const {
    const u8 *const wanted = static_cast<const u8 *>(p);
    if (wanted < reinterpret_cast<const u8 *>(this) || wanted >= reinterpret_cast<const u8 *>(this + 1)) return u16(wanted - data);
    u16 found = 0;
    pieces(*this, [&](u16 from, const u8 *own, std::size_t n) { if (wanted >= own && wanted < own + n) found = u16(from + (wanted - own)); });
    return found;
}
void Shop::take(const u8 *from) {
    record = {from[0], u16(from[1] | from[2] << 8), u16(from[3] | from[4] << 8), from[5], from[6], from[7]};
}
}
// What the texts name by its address: the English ones are printed by C (b3text.c).
extern "C" uint8_t b3_text_byte(uint16_t segment, uint16_t at) {
    return segment == memory::DataSegment ? *state::now().find(b3_ram(segment, 0), at) : b3_rb(segment, at);
}
extern "C" void b3_text_put(uint16_t segment, uint16_t at, uint8_t v) {
    if (segment == memory::DataSegment) *state::now().find(b3_ram(segment, 0), at) = v; else b3_wb(segment, at, v);
}
