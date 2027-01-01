// Where the game keeps what it works on: the one list of it, for rules, drawing, films, services, sound and all that is around them.
// Offsets in the data segment, in their order. Whoever has places of his own that nobody else asks for (texts, tables of a film) keeps them himself.
#pragma once
#include <cstdint>

namespace memory {
// The parts of the memory, as the original's segments (times 16): the services, the program that runs, the data of all of them.
inline constexpr std::uint16_t ServiceSegment = 0x0B99, CodeSegment = 0x0E19, DataSegment = 0x1E19;

enum : std::uint16_t {
    // ---- the hero, as the first part of a saved game (0800 to 0BFF): only names now for those who know a value by its address, all of it is in state.h
    HeroRecord = 0x0800, MapNumber = 0x0800, HeroProgram = 0x0802,
    Owed = 0x0804,                             // growth still to be paid out, life first
    HiddenTime = 0x0812, GuardTime = 0x0813, StopTime = 0x0814, PowerTime = 0x0815, PoisonTime = 0x0816, SilenceTime = 0x0817, BlindTime = 0x0818, UnknownRing = 0x0819,
    MagicPause = 0x081A, PoisonCures = 0x081C, SilenceCures = 0x081E, BlindCures = 0x0820, Fury = 0x0822, HeroStep = 0x0823,
    AttackScratch = 0x0824, BonusLeft = 0x0826, BonusRight = 0x0828, DefenceBonus = 0x082A, MagicBonus = 0x082C, ResistBonus = 0x082E,
    Options = 0x0832, SpeedOptions = 0x0833, MarkerChosen = 0x0834,
    LeftHand = 0x0840, Body = 0x0844, RightHand = 0x0848, MagicItem = 0x084C, Charms = 0x0850, Bag = 0x0858, BagBoxes = 0x0864, Boxes = 0x0894,       // 4 bytes for each thing: only their names now, they are in state.h
    SavedTime = 0x0954, SeenSum = 0x0968, SavedRandom = 0x096A, Gold = 0x096E, Medals = 0x0972, StoryNotes = 0x0976, WindOptions = 0x097A,
    VisitedMaps = 0x0A76, MapsOnQuickDisk = 0x0AF6,

    // ---- the map, as the other part of it: creatures (46 bytes each); all in state.h, too
    Creatures = 0x0BD2, CreatureSize = 0x2E, SolidCreatures = 32,
    HeroCondition = 0x0BD6, HeroAction = 0x0BD7, HeroPicture = 0x0BD8, HeroPlace = 0x0BDA, HeroTarget = 0x0BDC, HeroFacing = 0x0BDE,
    Life = 0x0BE2, MostLife = 0x0BE4, Magic = 0x0BE6, MostMagic = 0x0BE8, Strength = 0x0BEA, Intellect = 0x0BEE, Resist = 0x0BF0, Level = 0x0BF4, LevelPart = 0x0BF5,
    CreaturesOfMap = 0x0C00, Companions = 0x1136, Effects = 0x1192, EffectCount = 16,

    // ---- settings of the player, on the disk as they are here
    Settings = 0x2400, MusicWanted = 0x2400, PointerPace = 0x2401, Digital = 0x2403, SoundDriver = 0x2405, DisketteOptions = 0x2406, SlotInUse = 0x2407, QuickSlot = 0x2408,
    SettingsSize = 0x2410,

    // ---- pictures of the pointer and small letters
    PointerPictures = 0x2412, MarkerPicture = 0x2812, MarkerDots = 0x2832,   // 32 bytes mask, then 32 bytes for each plane
    SmallFont = 0x2892,

    // ---- sound (the driver's own: ../sound/driver.h)
    MusicState = 0x2E40, MusicClock = 0x2E41, FadeRequest = 0x2E43, FadeSpeed = 0x2E44, SoundWanted = 0x2E45, DriverLoaded = 0x2E6D, SoundChip = 0x2E6E, SoundOff = 0x2E6F,

    // ---- the large blocks, by their segments
    BufferSegment = 0x2FD0, TileSegment = 0x2FD2, PictureSegment = 0x2FD4, FrameSegment = 0x2FD6, SegmentA = 0x2FD8, SegmentB = 0x2FDA, SegmentC = 0x2FDC,
    SegmentD = 0x2FE0, SegmentE = 0x2FE2, ShapeSegment = 0x2FE4, PackedArea = 0x2FE6,
    PackedSegment = 0x2FEA, PackedAt = 0x2FEC, UnpackSegment = 0x2FEE, UnpackAt = 0x2FF0,

    // ---- pointer
    SlowPages = 0x3064, PointerUnder = 0x306E, NextPointerUnder = 0x3070, PointerLimits = 0x3074,      // limits: left, top, right, bottom
    PointerHidden = 0x307C, Buttons = 0x307E, ButtonsBefore = 0x307F, PointerX = 0x3080, PointerY = 0x3082, ShownX = 0x3084, ShownY = 0x3086, NextX = 0x3088, NextY = 0x308A,
    ReadArea = 0x308C, ReadButtons = 0x308D, ReadX = 0x308E, ReadY = 0x3090,
    Flipping = 0x3092, PointerLeft = 0x3093, Hurried = 0x3094, SmallFrames = 0x3095, PointerShape = 0x3096,

    // ---- counters that go down with each picture, and one that goes up
    FrameTimer = 0x3098, MessageFrames = 0x309A, FrameCounter = 0x309C, OnePageOnly = 0x30A0,
    Timers = 0x30A3, LetterPause = 0x30A5, Counter = 0x30A6, StepTimer = 0x30A7, WalkCounter = 0x30A8, MessageStays = 0x30A9,

    // ---- colours and pages
    Brightness = 0x30AA, Blink = 0x30AB, FadeStep = 0x30AC, CrossFade = 0x30AE, ColoursChanged = 0x30AF, FadeTo = 0x30B0, CyclePlace = 0x30B4, CycleOff = 0x30B5, CycleColours = 0x30B6,
    AllColours = 0x30D6, ColourSteps = 0x3106, PageDrawn = 0x3136, PageShown = 0x3137,

    MusicNow = 0x3138, MusicAt = 0x3139, MusicWords = 0x313B, KeysNow = 0x313E, KeysBefore = 0x314E, CommandHeld = 0x315E,

    // ---- files and disks
    Found = 0x3160, FoundName = 0x317E, DriveUnits = 0x31E0, UnitCount = 0x31FA, StartDrive = 0x31FB, SecondDrive = 0x31FC, OneDrive = 0x3200, AskAnyDrive = 0x3201, Quiet = 0x3202,
    File = 0x3203, FileFrom = 0x3205, FileSize = 0x3209, FileSizeHigh = 0x320B, Failure = 0x320D, MemberDate = 0x3217, MemberTime = 0x3219, MemberSize = 0x321B,
    WantedDisk = 0x321D, WantedDrive = 0x321E, MemberEntry = 0x321F, DriveOfDisk = 0x3222, DriveOfMasterDisk = 0x322A, Root = 0x3232, Path = 0x3278, DiskLabel = 0x3304,
    ArchiveMain = 0x330F, ArchiveOfHeroes = 0x3318, ArchiveOfPictures = 0x3321, ArchiveOfStates = 0x332A, NameOfStates = 0x332B, ArchiveOfMaps = 0x3333, IndexExtension = 0x333C, DataExtension = 0x3341,
    Programs = 0x3366, DriverName = 0x339A, MusicName = 0x33A7, MemberMap = 0x33B4, FileOfSettings = 0x33C1, StateFrom = 0x33EE, StateTo = 0x33EF, FirstDamaged = 0x33F0, ClockRead = 0x37C2,

    // ---- what the pointer means at which place of the screen, and the keys
    Areas = 0x49C8, Keys = 0x5968, KeysEscape = 0x596B, KeysDown = 0x5976,

    // ======== from here on only while the game itself runs; menu and films have their own things there

    // ---- tables
    GameAreas = 0x6CC2, OptionAreas = 0x6EBE, MapAreas = 0x6FC2, Steps = 0x70F6, DoorFrames = 0x7106, ChestFrames = 0x7116, BigDigits = 0x7B9E, MapFont = 0x7CFE,
    MemberMapProgram = 0x8197, MemberMonsters = 0x81A4, MemberHeroProgram = 0x81B1, MemberHero = 0x81BE, MemberLand = 0x81CB, MemberShapes = 0x81D8, MemberLetters = 0x81E5,
    MemberTexts = 0x81F2, MemberPortraits = 0x81FF, Glitter = 0x8226,

    // ---- text
    TextColour = 0x825E, SmallInk = 0x8260, SmallShade = 0x8262, MessageLine = 0x8264, MessageColumn = 0x8265, MessageScroll = 0x8266,
    LastColour = 0x8268, MessageOver = 0x826A, TalkAt = 0x826C, TalkLine = 0x826E, TalkColumn = 0x826F, TalkFull = 0x8270, TalkLinesFree = 0x8272, Dashes = 0x8274, TextEnd = 0x8276, NarrationAt = 0x8278, NarrationDown = 0x827A,

    // ---- gauges and numbers of the panel
    MarkedName = 0x8290, GoldText = 0x8295, Digits = 0x82B2, DigitsEnd = 0x82BA, WideDigits = 0x82BB, Bcd = 0x82BC,

    // ---- the course of the game
    Tick = 0x82C0, ListChosen = 0x82C5, ListNumber = 0x82C7, SwingWeapon = 0x82CE, SwingExtra = 0x82D0, ShownLeft = 0x82D2, ShownRight = 0x82D4, ShownDefence = 0x82D6,
    RevivalRing = 0x82D8, Dying = 0x82DA, NoRestart = 0x82DB, HeroMoved = 0x82DC, HeroStill = 0x82DD, StepHeld = 0x82DE, Ghost = 0x82DF, WindowOpen = 0x82E0, Asleep = 0x82E1,
    SnoreCount = 0x82E3, SnorePace = 0x82E4, PictureBefore = 0x82E5, StatusTexts = 0x82E6, Turning = 0x82EE, Struggles = 0x82EF, Snare = 0x82F0,
    StairsPlace = 0x82F4, StairsFacing = 0x82F6, StairsMap = 0x82F7, StairsTaken = 0x82F8, PlayTime = 0x82F9, PlayTimeHigh = 0x82FB, StepsTaken = 0x82FD, Kills = 0x8301, Deaths = 0x8305, ClockUnused = 0x8307,
    MusicBefore = 0x8309, MusicOfScene = 0x830A, LoadedByScroll = 0x830B, FightStyle = 0x830D, Swing = 0x830F, EquipmentChanged = 0x8311, Wear = 0x8313, Outcome = 0x8314,
    KeepWeapon = 0x8315, Thrown = 0x8317, ShapeSizes = 0x8319, LettersLoaded = 0x831B, MonstersLoaded = 0x831C, AreaNumber = 0x831D, HeroShapes = 0x831E, ShapesC = 0x8320, ShapesB = 0x8321,
    ShapesA = 0x8322, LandLoaded = 0x8323, SpaceHeld = 0x8324, DamageRules = 0x8325,

    // ---- view of the dungeon
    WallsEnd = 0x834C, WalkHeight = 0x834E, FlyHeight = 0x834F, Doors = 0x8350, DoorKinds = 0x835C, SquareBefore = 0x8362, Plate = 0x8364, PlateAt = 0x8366,
    ViewCorner = 0x836A, NewTiles = 0x836C, Blend = 0x836E, PictureHeld = 0x836F, SleepShown = 0x8370, LastInFront = 0x8372, FirstInFront = 0x8374, HalfSteps = 0x8382, GhostSteps = 0x838A,
    CornerSteps = 0x8396, ViewTables = 0x839E, SpriteTables = 0x83DE, TileRowStep = 0x83FE, WaterTiles = 0x8400, WaterPhase = 0x8404, WaterWait = 0x8406,

    // ---- the way that he walks by himself, modes, small map
    WayQueueIn = 0x8408, WayQueueOut = 0x840A, WayQueued = 0x840C, Way = 0x840E, WayLegs = 0x8410, OnHisWay = 0x8411, TrapsAs = 0x8412, WayStruck = 0x8413,
    Side = 0x8417, MessageBlink = 0x8418,
    MapRedraw = 0x8434, MapUnder = 0x8436, MapFacing = 0x8437, MarkerMode = 0x8439, MarkerShown = 0x843B, MarkerShownBig = 0x843C, MapCorner = 0x843D,

    // ---- shops and boxes
    ShelfText = 0x8446, GameNumber = 0x845D,
    Refused = 0x84C4, Trap = 0x84C8, TrapMap = 0x84CA, TrapPlace = 0x84CC,
    CurtainStep = 0x84E8, CurtainOpens = 0x84E9, CurtainPace = 0x84EA, CurtainWait = 0x84EB, CurtainCharacter = 0x84EC,

    // ---- chance, patterns of spells, colours, kinds of things
    Random = 0x84EE, BoltTemplate = 0x8544, NovaTemplate = 0x8572, ImageTemplate = 0x85CE, BeamTemplate = 0x85FC, ShadowTemplate = 0x862A,
    Tinted = 0x8658, TintedBefore = 0x8659, BetterArmour = 0x865A, GradePrices = 0x869A, Items = 0x8C2A, SceneColours = 0x9450, MapColours = 0x94B0,

    // ---- work of the drawing
    WaterPictures = 0xBB28, Overlay = 0xCB28, OverlayOn = 0xCEF2,

    // ---- the square before the last one that looked, the blow under way
    PauseSteps = 0xD450, HeroFlies = 0xD451, Looker = 0xD454, AheadTile = 0xD456, AheadCell = 0xD458, AheadCreature = 0xD45A, AheadItem = 0xD45C, AheadThing = 0xD45E, Pushed = 0xD460,
    AheadPlace = 0xD464, AheadSquare = 0xD466, Power = 0xD468, VictimLevel = 0xD46A, SheetItem = 0xD46C, SheetSlot = 0xD46E, Combo = 0xD470, Dodge = 0xD472,
    Scene = 0xD4B6, Saved = 0xD4B7,

    // ---- in a shop
    Price = 0xF25D, UsesBefore = 0xF261, NewUses = 0xF262, TextsAt = 0xF300,
};
// Only in saved games and in programs just loaded: here the drawing had what it now has in ../draw/scratch.h, and all of the second
// list is in state.h.
namespace saved {
enum : std::uint16_t {                         // state::Items
    OwnEnd = 0x0954, StoreCount = 0x0B36, GroundItems = 0x1472, LastGroundItem = 0x152C, GroundItemSize = 6, GroundItemCount = 32,
    Carried = 0x84CE, BoxSeen = 0xD4B8, Goods = 0xF149, StoredHere = 0xF1A9, StoredThere = 0xF1D1,
};
enum : std::uint16_t { FloorAt = 0x1780, SquaresSeen = 0x1800, HeroMap = 0x1802, Ground = 0x1C02, EventSquares = 0x2002, FloorName = 0x2102 };      // state::Floor
enum : std::uint16_t { ShiftedShape = 0x37C8, UnderPointer = 0x47C8, NextUnderPointer = 0x48C8, TileKinds = 0xB0A8, SmallMapSeen = 0xCF10, WholeMapSeen = 0xD050, ModesSeen = 0xD4E8 };
enum : std::uint16_t {
    GaugeInk = 0x827C, GaugeEmpty = 0x827E, GaugeInkEdge = 0x8280, GaugeEmptyEdge = 0x8282, CountInk = 0x8284, CountShade = 0x8286, SeenLife = 0x8330,
    SeenMostLife = 0x8332, SeenMagic = 0x8334, SeenMostMagic = 0x8336, SeenStrength = 0x8338, SeenIntellect = 0x833A, SeenResist = 0x833C, SeenLevel = 0x833E,
    StrengthLook = 0x8340, LifeLook = 0x8341, Target = 0x8342, TargetFrames = 0x8344, NextTarget = 0x8346, TargetLife = 0x8348, TargetMost = 0x834A,
    ShopMode = 0x8414, ButtonMode = 0x8416, MusicOfShop = 0x841A, FirstShown = 0x8455, Marked = 0x8457, ShopBoxOpen = 0x8459, OutsideShop = 0x845A,
    ShopNumber = 0x845C, SeenSlots = 0x8460, KeptBag = 0xF0FA, MusicOutside = 0xF136, ShelfList = 0xF137, ShelfCount = 0xF139, HereList = 0xF13A,
    HereCount = 0xF13C, ThereList = 0xF13D, ThereCount = 0xF13F, Talked = 0xF140, Portrait = 0xF141, ShopName = 0xF142, ShopTalk = 0xF144, GameText = 0xF146,
    ShopModes = 0xF147, GoodsCount = 0xF148, SeenShelf = 0xF235,
};
}
}
