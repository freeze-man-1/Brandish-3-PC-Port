#include "bind.h"
using namespace rules;
// Hand pairs of the four heroes; programs 4 to 10 use the first list.
constexpr struct { u16 at; int count; } Pairs[] = {{0x7D6E, 25}, {0x7DD2, 16}, {0x7E12, 25}, {0x7E76, 16}};
Game bindGame(u8 *memory, Outside *out, int kind, state::Now &own) {
    const auto pairs = Pairs[kind < 4 ? kind : 0];
    u8 *d = memory + DataSegment * 16, *c = memory + CodeSegment * 16;
    auto b = [d](unsigned o) -> u8 & { return d[o]; };
    auto w = [d](unsigned o) -> u16 & { return *reinterpret_cast<u16 *>(d + o); };
    auto at = [d]<class T>(T *, unsigned o) { return reinterpret_cast<T *>(d + o); };
#define PTR(T, o) at((T *)nullptr, o)
    return Game{
        .out = out, .memory = d, .own = own, .random = own.course.random,
        .creatures = own.creatures, .hero = own.creatures[0], .effects = own.creatures + 32,
        .boltTemplate = *PTR(Creature, memory::BoltTemplate), .novaTemplate = *PTR(Creature, memory::NovaTemplate),
        .items = PTR(ItemType, memory::Items), .betterArmour = d + memory::BetterArmour, .handPairs = PTR(HandPair, pairs.at), .handPairCount = pairs.count,
        .levels = reinterpret_cast<LevelRow *>(c + 0xD711), .pointSize = c + 0xD70E, .swings = reinterpret_cast<SwingLook *>(c + 0xE5C9), .steps = PTR(Place, memory::Steps),
        .leftHand = own.items.own[state::Items::LeftHand], .rightHand = own.items.own[state::Items::RightHand], .body = own.items.own[state::Items::Body],
        .magicItem = own.items.own[state::Items::Magic], .charms = own.items.own + state::Items::Charms, .noWeapon = *PTR(Slot, 0),
        .bonusLeft = own.hero.bonusLeft, .bonusRight = own.hero.bonusRight, .attackScratch = own.hero.attackScratch, .defenceBonus = own.hero.defenceBonus,
        .magicBonus = own.hero.magicBonus, .resistBonus = own.hero.resistBonus, .fightStyle = own.course.fightStyle, .statusTexts = &w(memory::StatusTexts),
        .shownLeft = own.course.shownLeft, .shownRight = own.course.shownRight, .shownDefence = own.course.shownDefence,
        .owed = own.hero.owed,
        .hiddenTime = own.hero.hiddenTime, .guardTime = own.hero.guardTime, .unknownTime = own.hero.stopTime, .powerTime = own.hero.powerTime,
        .poisonTime = own.hero.poisonTime, .silenceTime = own.hero.silenceTime, .blindTime = own.hero.blindTime, .lastTime = own.hero.unknownRing,
        .magicPause = own.hero.magicPause, .poisonCures = own.hero.poisonCures, .silenceCures = own.hero.silenceCures, .blindCures = own.hero.blindCures,
        .tick = own.course.tick, .frame = own.console.frameCounter,
        .heroProgram = own.hero.program, .mapNumber = own.hero.map, .dying = own.course.dying, .asleep = own.course.asleep,
        .frozenWorld = own.console.stepTimer, .floorTile = own.course.landLoaded, .refused = own.course.refused,
        .heroStep = own.hero.step, .equipmentChanged = own.course.equipmentChanged,
        .target = own.course.aheadCreature, .targetPlace = own.course.aheadPlace, .power = own.course.power, .victimLevel = own.course.victimLevel,
        .side = own.course.side, .outcome = own.course.outcome, .wear = own.course.wear, .swing = own.course.swing,
        .swingWeapon = own.course.swingWeapon, .swingExtra = own.course.swingExtra,
        .gaugeTime = own.panel.targetFrames, .gaugeOf = own.panel.nextTarget, .brokenItem = own.course.sheetItem,
        .kills = own.course.kills,
        .soundOff = b(memory::SoundOff), .sound = *PTR(Sound, memory::SoundWanted),
        .shownStrength = own.panel.strength, .shownMagic = own.panel.magic, .shownMagicMax = own.panel.mostMagic, .smallInk = own.course.smallInk,
        .kind = kind,
        .beamTemplate = *PTR(Creature, memory::BeamTemplate), .imageTemplate = *PTR(Creature, memory::ImageTemplate), .companions = own.creatures + 30,
        .groundItems = reinterpret_cast<GroundItem *>(own.items.field.ground), .ground = own.floor.ground, .seen = own.floor.seen, .borderTile = own.floor.borderTile,
        .walkLimit = own.course.walkHeight, .flyLimit = own.course.flyHeight,
        .looker = own.course.looker, .aheadTile = own.course.aheadTile, .aheadCell = own.course.aheadCell, .aheadSquare = own.course.aheadSquare, .aheadItem = own.course.aheadItem, .aheadThing = own.course.aheadThing,
        .heroMoved = own.course.heroMoved, .heroStill = own.course.heroStill, .quietMove = own.console.cycleOff, .trapState = own.course.mapUnder,
        .trap = own.course.trap, .plate = own.course.plate, .stepsTaken = own.course.stepsTaken,
        .button = own.panel.button, .aiming = own.course.onHisWay, .fury = own.hero.fury, .keepWeapon = own.course.keepWeapon, .quakeTime = own.course.ghost, .worldPause = own.console.counter,
        .doors = own.course.doors, .doorFrames = d + memory::DoorFrames, .chestFrames = d + memory::ChestFrames,
        .stairsPlace = own.course.stairsPlace, .stairsFacing = own.course.stairsFacing, .stairsTaken = own.course.stairsTaken,
        .turning = own.course.turning, .mapMarked = own.course.mapFacing, .options = reinterpret_cast<u8 &>(own.hero.options), .unknownRing = own.hero.unknownRing,
        .thrown = own.course.thrown, .drawing = own.console.onePageOnly, .pushed = own.course.pushed,
        .view = own.course.viewCorner, .viewShift = PTR(Place, memory::CornerSteps),
        .shownLife = own.panel.life, .shownLifeMax = own.panel.mostLife,
        .code = c, .keys = d + memory::Keys, .stopTime = own.hero.stopTime,
        .stepHeld = own.course.stepHeld, .revivalRing = own.course.revivalRing, .noRestart = own.course.noRestart, .screenOpen = own.course.windowOpen,
        .snoreCount = own.course.snoreCount, .snorePace = own.course.snorePace, .pictureBefore = own.course.pictureBefore, .musicBefore = own.course.musicBefore, .musicNow = b(memory::MusicNow), .musicOn = b(memory::MusicState),
        .struggles = own.course.struggles, .snare = own.course.snare, .spaceHeld = own.course.spaceHeld,
        .frameTimer = own.console.frameTimer, .commandHeld = w(memory::CommandHeld), .combo = own.course.combo, .dodge = own.course.dodge,
        .speedOptions = (&reinterpret_cast<u8 &>(own.hero.options))[1], .marker = own.hero.marker, .trapCell = own.course.mapRedraw, .mapCorner = own.course.mapCorner, .pointerRead = own.console.readArea, .pointerX = own.console.readX, .pointerY = own.console.readY, .pointerInMap = own.course.markerMode,
        .heroRedraw = own.course.scene, .mapStep = b(memory::QuickSlot), .pauseTimer = own.console.counter, .areaNumber = own.course.areaNumber, .deaths = own.course.deaths,
        .route = own.course.way, .routeSteps = own.course.wayLegs, .routeStruck = own.course.wayStruck,
        .gold = own.story.gold, .chestItems = reinterpret_cast<GroundItem *>(own.items.field.chests),
        .inspected = own.course.sheetSlot, .goldText = d + memory::GoldText, .tileTexts = own.floor.tileTexts,
        .shadowTemplate = *PTR(Creature, memory::ShadowTemplate), .glitter = d + memory::Glitter, .gradePrices = &w(memory::GradePrices),
        .shop = {.price = own.course.price, .openBox = own.shop.openBox, .usesBefore = own.course.usesBefore, .newUses = own.course.newUses, .mode = own.shop.mode,
            .shown = own.shop.count, .storedHere = own.shop.countHere, .storedElsewhere = own.shop.countThere, .storeCount = own.items.store.count,
            .here = own.items.shelves.here, .elsewhere = own.items.shelves.there, .store = own.items.store.things,
            .elsewhereOwners = own.items.shelves.owners, .storeOwners = own.items.store.owners, .shelves = reinterpret_cast<u8 *>(own.items.shelves.goods), .shownBag = reinterpret_cast<u8 *>(own.panel.things),
            .shownHere = reinterpret_cast<u8 &>(own.shop.shelf[18]), .shownElsewhere = reinterpret_cast<u8 &>(own.shop.shelf[19]), .outside = reinterpret_cast<Place &>(own.shop.outside)},
        .eventSquares = own.floor.eventSquares, .windOptions = own.story.notes[memory::WindOptions - memory::StoryNotes], .stairsMap = own.course.stairsMap,
        .events = own.floor.notes, .waterPhase = own.course.waterPhase,
    };
}
