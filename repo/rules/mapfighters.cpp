// More creatures of single maps: fighters, guards and their missiles, and the pieces of larger beasts.
#include "mapcreatures.h"

namespace rules {
namespace {
constexpr u8 Below = 0x20;                    // mode: out of the way
constexpr u8 HalvesBeam = 0x20;               // trait

// ---- missiles

// Burns for some frames on one square, in every other frame.
void burning(Game &g, Creature &c, u8 against, bool throws) {
    if (Creature *v = preyAt(g, c.target)) {
        if (!(c.wait & 1)) {
            u16 power = c.power();
            if (v->traits & against) power = (power >> 1) + (power >> 2);
            v->state &= ~Guarding;
            castAt(g, c, *v, power);
            if (throws && v == &g.hero && v->life && !(v->action & 0x3F)) knockHero(g, c.facing);
        }
        if (v != &g.hero) showGauge(g, *v);
    }
    c.picture ^= 1;
    if (!--c.wait) vanish(c);
}
void slowBolt(Game &g, Creature &c) {         // a quarter of a square in each frame
    c.picture ^= 1;
    Place at;
    if (course(g, c, at) != Course::Free) return vanish(c);
    advance(g, c, 0);
    Creature *v = creatureOver(g, c);
    if (!v) return;
    if (v->traits & Reflects) {
        c.facing ^= 2;
        c.action ^= 0x82;
        advance(g, c, 0);
        playSound(g, 7, 9);
    } else castAt(g, c, *v, c.power());
    if (v != &g.hero) showGauge(g, *v);
    vanish(c);
}
// Finds its way to the hero in eight directions. Some hurt, the others only take his protection away.
void seeker(Game &g, Creature &c) {
    constexpr u8 Waits = 1 << 3;
    c.picture = (c.picture + 1) & 3;
    if (--c.wait & 0x80) return vanish(c);
    bool pauses = false;
    if (doing(c)) {
        const u8 phase = (c.action + 1) & 3;
        c.action &= 0xC0;
        if (phase) { c.action |= phase | Waits; pauses = true; }
    }
    Creature *v = nullptr;
    if (!pauses) {
        const bool along = c.facing == g.hero.facing, under = phaseOf(c);
        const Place at = along ? c.place : c.target;
        if (!along || !under) if (offMap(at) || heightAt(g, at) >= g.flyLimit) return vanish(c);
        if (!under) {
            c.target = at;
            if (!--c.wait) return vanish(c);
            if (lowRandom(g) <= 0x30) { c.action |= Waits; pauses = true; }
            else {
                const u8 way = eightWays(c.place, g.hero.place);
                if (way == 0xFF) v = &g.hero;
                else {
                    c.facing = way;
                    if (heightAt(g, ahead(g, c.place, way, 4)) >= g.flyLimit) return vanish(c);
                }
            }
        }
        if (!pauses && !v) {
            const Place next = c.place + g.steps[c.facing & 7];
            if (offMap(next)) return vanish(c);
            c.place = next;
            c.action = (c.action & 0xF8) | ((c.action + 1) & 3);
        }
    }
    if (!v) v = creatureOver(g, c);
    if (!v || !isPrey(g, v)) return;
    const bool disarms = u8(c.magic);
    if (!disarms) {
        v->state &= ~Guarding;
        castAt(g, c, *v, c.power());
        blowSound(g, Hit::Light);
    }
    if (v->life && v == &g.hero) {
        if (disarms) { if (v->state & Shielded) { v->state &= ~Shielded; g.guardTime = 0; } }
        else thaw(*v);
    }
    vanish(c);
}
void tracer(Game &g, Creature &c) {           // of the second creature; it lasts as long as that one
    c.picture ^= 1;
    const Creature &m = g.creatures[2];
    if (m.flags & Free) return vanish(c);
    const bool along = c.facing == g.hero.facing, under = phaseOf(c);
    if (!along || !under) {
        if (offMap(along ? c.place : c.target)) return vanish(c);
        Place next;
        if (!under && !squareAhead(g, c, c.facing, next)) return vanish(c);
    }
    advance(g, c, 0);
    if (same(m.place, c.place)) return vanish(c);
    Creature *prey = preyAt(g, c.place);
    const bool early = prey;
    advance(g, c, 0);
    if (!early) {
        if (same(m.place, c.place)) return vanish(c);
        prey = preyAt(g, c.place);
    }
    if (prey) castAt(g, c, *prey, c.power());
}
// A thing that somebody throws: it stays where it falls, or opens a door when it falls on the right square.
struct Mark { u16 square, door; u8 priority; };
void thrownThing(Game &g, Creature &c, const Mark &mark) {
    auto flies = [&]() -> Creature * {
        if (offMap(c.target) || heightAt(g, c.target) >= g.flyLimit) return nullptr;
        if (!phaseOf(c)) {
            Place next;
            if (!--c.wait || !squareAhead(g, c, c.facing, next) || heightAt(g, next) >= g.flyLimit) return nullptr;
        }
        for (int i = 0; i < 2; i++) { advance(g, c, 0); if (Creature *v = creatureOver(g, c)) return v; }
        return &c;                            // nobody there
    };
    Creature *v = flies();
    if (v == &c) return;
    if (v && !(v->traits & Untouchable)) {
        strike(g, c, *v, c.power());
        playSound(g, 1, 3);
        if (v != &g.hero) showGauge(g, *v);
    }
    vanish(c);
    if (c.pace) return;
    const Place at{u8(c.target.y & 0xFC), u8(c.target.x & 0xFC)};
    const u8 height = heightAt(g, at);
    if (height >= g.walkLimit) return;
    Trap t{};
    if (g.out->mapTrap(c, height, word(at), t)) {
        if (squareAt(at) == mark.square && isAt(g, mark.door, ClosedDoor)) put(g, mark.door, 0x94, 0x14, mark.priority);
        return;
    }
    GroundItem &i = groundPlace(g);
    i.slot = {u8(c.picture + 0x2C), 1, 0, 1};
    i.place = at;
}

// ---- fighters

// Lies as a thing until somebody wakes it (action 2). Sometimes it runs into the one before it.
void sleeper(Game &g, Creature &m) {
    constexpr u8 Rising = 2;
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) return fighterBlow(g, m, {.eager = 0, .wait = m.pace, .fixedPicture = 1, .alwaysPosing = true, .everyPhaseHits = true});
    if (doing(m) == Rising) {
        if (const u8 phase = nextPhase(m)) { m.picture = phase + 2; return; }
        m.action = m.picture = 0;
        m.flags &= ~Object;
        return;
    }
    m.picture = 0;
    if (m.action & 7) { step(g, m, 0); m.picture = m.action & 1; return; }
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, false); return; }
    const u8 luck = lowRandom(g);
    if (luck < 0x30) { begin(m, Striking, 2); m.wait = 0; }
    else if (luck <= 0x50) { m.mode &= ~HasTurned; advance(g, m, 0); m.picture = 1; }
}
void restless(Game &g, Creature &m) {         // when it has looked for the hero long enough it becomes another program
    if (gone(g, m) || !(--m.wait & 0x80)) return;
    m.wait = 0;
    m.state &= ~(Posing | Frozen);
    m.picture = 12;
    if (phaseOf(m)) { const u8 before = m.action; step(g, m, 0); m.picture |= (before + 1) & 1; return; }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        Creature *prey = preyAhead(g, m);
        if (prey) { prey->state &= ~Guarding; hit(g, m, *prey); }
        m.wait = 4;
        m.action &= 0xC0;
        const Place p = ahead(g, m.place, m.facing, 4);       // the blow misses a hero who cannot be seen, but he is thrown all the same
        if (same(p, g.hero.place) || same(p, g.hero.target)) knockHero(g, m.facing);
        return;
    }
    if (turnToPrey(g, m, around)) return;
    m.mode &= ~HasTurned;
    if (!g.dying) {
        if (--m.magic & 0x8000) {
            begin(m, Falling);
            m.program = 11;
            m.magic = 10;
            m.traits = (m.traits & 0x8F) | HalvesIce;
            return;
        }
        if (stepToHero(g, m)) return;
    }
    stroll(g, m, true);
}
void thrower(Game &g, Creature &m) {          // strikes, or throws a net while the hero is not in one
    constexpr u8 Throws = 2;
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m) == Striking) {
        m.action &= 0xC0;
        m.picture = 2;
        m.wait = 4;
        m.state &= ~Posing;
        return;
    }
    if (doing(m) == Throws) {
        if (phaseOf(m) == 1) {
            m.action = (m.action + 1) & 0xC0;
            m.picture = 2;
            m.wait = 3;
            return;
        }
        m.action++;
        m.picture++;
        m.wait = 1;
        launch(g, missile(g, m, 5, 13), 15, 5);
        return;
    }
    m.picture = 2;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture |= (before + 1) & 1; return; }
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) { if (!turnToPrey(g, m, around)) stroll(g, m, false, true); return; }
    if (!g.struggles && randomWord(g) & 0x100) {
        begin(m, Throws);
        m.wait = 1;
        return;
    }
    begin(m, Striking);
    m.picture = 4;
    Creature *prey = preyAhead(g, m);
    if (!prey) return;
    strike(g, m, *prey, m.power());
    playSound(g, 4, 6);
    m.wait = 1;
    m.state |= Posing;
}
void spinningBlade(Game &g, Creature &m) {    // turns while it flies to the hero
    g.looker = g.address(&m);
    if (--m.wait & 0x80) return vanish(m);
    m.state &= ~Frozen;
    auto spin = [&] { m.facing = (m.facing + 1) & 3; };
    auto on = [&] { flyOn(g, m); spin(); };
    auto choose = [&] {
        const bool open = aroundOpen(g, m) & (Left | Ahead | Right);
        flyAnywhere(g, m);
        if (open) spin();
    };
    if (Creature *prey = preyAt(g, m.place); prey && doing(g.hero) != Falling && !g.dying) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        return vanish(m);
    }
    if (m.action & 7) { step(g, m, 0); return spin(); }
    const u8 around = preyAround(g, m);
    if (around & Ahead) {
        m.mode &= ~HasTurned;
        return shutAhead(g, m, m.facing) ? on() : choose();
    }
    if (around & Behind) { turnBy(g, m, randomBelow(g, 2) * 2 - 1); return; }
    if (!around && m.mode & HasTurned) return on();
    const u8 direction = directionToHero(g, m);
    if (creatureAhead(g, m, direction) || shutAhead(g, m, direction)) return choose();
    const bool turned = m.facing != direction;
    m.facing = direction;
    if (turned) return;
    step(g, m, 0);
    m.mode &= ~HasTurned;
    spin();
}
// A great bird: it flies, perches, walks and pecks.
void bird(Game &g, Creature &m) {
    enum : u8 { Walks = 2, Perches = 3 };
    if (gone(g, m) || !ready(m, Frozen)) return;
    if (doing(m)) m.wait = 0;
    auto rises = [&] { m.action &= 0xC0; m.picture = 0; };
    auto findsFallen = [&] {                  // he is dying: it turns to him as if he was alive
        if (!g.dying) return false;
        const u8 dying = g.dying;
        g.dying = 0;
        const u8 around = preyAround(g, m);
        g.dying = dying;
        if (around) m.facing = directionToHero(g, m);
        return around != 0;
    };
    auto walks = [&](auto &perches) {
        m.picture = 4;
        if (phaseOf(m)) { step(g, m, 0); m.picture += phaseOf(m); return; }
        if (preyAround(g, m) & Ahead) {
            if (randomWord(g) < 0x4000) return perches(perches);
            begin(m, Striking, 1);
            m.picture = 2;
            return;
        }
        if (g.dying) { if (findsFallen()) return perches(perches); }
        else {
            const u16 luck = randomWord(g);
            if (luck < 0x2000) return perches(perches);
            if (luck < 0x4000) return rises();
        }
        stroll(g, m, false);
    };
    auto perches = [&](auto &again) -> void {
        do {
            const u8 phase = (m.action + 1) & 3;
            begin(m, Perches, phase);
            m.picture = 4 | (phase & 1);
            if (phase) return;
        } while (findsFallen());
        const u16 luck = randomWord(g);
        if (!(luck & 15)) { begin(m, Walks); return walks(again); }
        if (!(luck & 7)) rises();
    };
    switch (doing(m)) {
    case Striking: {
        const u8 phase = nextPhase(m);
        m.state &= ~Posing;
        if (!phase) return rises();
        m.picture = 2;
        if (phase != 2) return;
        m.picture = 3;
        if (Creature *prey = preyAhead(g, m)) { m.state |= Posing; hit(g, m, *prey); }
        return;
    }
    case Walks: return walks(perches);
    case Perches: return perches(perches);
    }
    m.picture ^= 1;
    if (Creature *prey = preyAt(g, m.place)) {
        strike(g, m, *prey, m.power());
        playSound(g, 3, 5);
        if (m.action & 7) return glide(g, m, 0);
        flyOn(g, m);
        if (m.action & 7) return;
    } else if (m.action & 7) return glide(g, m, 0);
    if (findsFallen() || !(randomWord(g) & 7)) return perches(perches);
    flyAround(g, m);
}

// ---- map 7: one that changes its shape. The first creature walks, the third crawls; the second follows the first as its shadow

void shadowFollows(Game &g) {
    const Creature &m = g.creatures[1];
    Creature &shadow = g.creatures[2];
    if (m.flags & Free) { shadow.flags |= Free; return; }
    shadow.flags &= ~Free;
    shadow.state = m.state;
    shadow.picture = m.picture;
    shadow.facing = m.facing;
    shadow.place = ahead(g, m.place, g.hero.facing & 3, 4);
}
// Heavier in its first shape: it stamps, and stones fall from the ceiling. False: the shadow stays behind for once.
bool stamps(Game &g, Creature &m) {
    const u8 phase = (m.action + 1) & 7;
    m.action &= 0xC0;
    if (!phase) {
        m.state &= ~Posing;
        m.picture = 0;
        const Walk w = wander(g, m);
        if (w == Walk::Turned) return true;
        if (w == Walk::TurnedAtCorner) { step(g, m, 0); m.mode &= ~HasTurned; }
        m.picture |= 1;
        return true;
    }
    begin(m, Striking, phase);
    m.state |= Posing;
    if (phase == 1) g.quakeTime = 22;
    m.picture = 2 + ((phase - 1) & 1);
    u16 at = squareAt(g.hero.target);
    if (at >> 8 < 4 || at >> 8 > 15 || u8(at) < 3 || u8(at) > 14) return true;
    for (int stones = (randomWord(g) & 1) + 1; stones--;) {
        Creature *c = g.creatures + 21;
        while (c < g.creatures + 30 && !(c->flags & Free)) c++;
        if (c == g.creatures + 30) return true;
        c->flags &= ~Free;
        c->picture = 0;
        c->wait = 7;
        at = squareAt(g.hero.target);
        do {
            const u8 x = (at >> 8) + randomBelow(g, 3) - 2;
            at = u16(x << 8 | u8(u8(at) + randomBelow(g, 3) - 2));
        } while (g.walkLimit < g.ground[cellOfSquare(at)] >> 2);
        c->place = c->target = place(at << 2);
    }
    return false;
}
// It keeps to the brown floor where it can. Otherwise as above.
bool changerStalks(Game &g, Creature &m) {
    constexpr u8 Brown = 0x35;
    if (preyAround(g, m) & Ahead && preyAhead(g, m) == &g.hero) {
        g.hero.state &= ~Guarding;
        hit(g, m, g.hero);
        knockHero(g, m.facing);
        m.mode &= ~HasTurned;
        step(g, m, 0);
        m.picture |= 1;
        return true;
    }
    u8 floors = 0;
    for (int i = 0; i < 4; i++) floors = floors << 1 | (heightAt(g, ahead(g, m.place, (m.facing - 2 + i) & 3, 4)) == Brown);
    if (floors & Ahead) return stamps(g, m);
    if (floors && !(floors & Behind)) turnAtCorner(g, m, floors);
    else stroll(g, m, false, true);
    return true;
}
bool changerWalks(Game &g, Creature &m) {
    enum : u8 { Melts = 2, Rises = 3 };
    const bool first = m.program == 11;
    const u8 Upright = first ? 0 : 4;
    if (first && doing(m) == Striking) return stamps(g, m);
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (!phase) { m.action &= 0xC0; m.picture = Upright; m.state &= ~Posing; return true; }
        m.picture = Upright + phase;
        m.state |= Posing;
        m.wait = 1;
        if (phase != 3) return true;
        Creature &e = newEffect(g, m);
        e.program = Afterimage;
        e.wait = 2;
        e.picture = 0x20;
        m.action = 0;
        for (int i = 0; i < 3; i++) advance(g, e, 0);
        Creature *prey = preyAhead(g, m);
        if (!prey) return true;
        prey->state &= ~Guarding;
        hit(g, m, *prey);
        if (prey == &g.hero) knockHero(g, m.facing);
        return true;
    }
    if (doing(m) == Melts) {
        m.wait = 1;
        if (++m.picture != 9) { m.mode |= Below; return true; }
        Creature &other = g.creatures[3];
        other.flags = (other.flags & ~Free) | Object;
        other.picture = other.wait = other.action = 0;
        other.place = other.target = m.place;
        return true;
    }
    if (doing(m) == Rises) {
        if (--m.picture != 7) return true;
        m.picture = Upright;
        m.action = 0;
        m.wait = 3;
        m.state |= WasHit;
        return true;
    }
    m.picture = Upright;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture |= (before + 1) & 1; return true; }
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        m.action |= Melts << 3;
        m.picture = 8;
        m.wait = 0;
        m.flags |= Object;
        return true;
    }
    if (first) return changerStalks(g, m);
    const u8 around = preyAround(g, m);
    if (!(around & Ahead)) {
        if (turnToPrey(g, m, around)) return true;
        m.mode &= ~HasTurned;
        if (!stepToHero(g, m)) stroll(g, m, false);
        return true;
    }
    if (lowRandom(g) > 0x40) return true;
    begin(m, Striking, 1);
    m.wait = 0;
    return true;
}
void changer(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (ready(m, Frozen)) {
        if (doing(m) == 2 && m.picture == 11) {               // it has melted away
            m.wait = 1;
            m.picture = 12;
            vanish(m);
            m.mode &= ~Below;
            m.flags &= ~Object;
            return;
        }
        if (!changerWalks(g, m)) return;
    }
    shadowFollows(g);
}
void changerCrawls(Game &g, Creature &m) {
    enum : u8 { Grows = 1, Pauses = 2 };
    constexpr u8 Grass = 0x18;
    if (gone(g, m)) return;
    m.flags &= ~Object;
    if (!ready(m, Frozen)) return;
    if (doing(m) == Grows) {
        m.picture++;
        if (!(m.action & 2)) {
            if (m.picture != 8) return;
            m.picture = 4;
            m.action = (m.action & 0xF8) | ((m.action + 1) & 3);
            return;
        }
        if (m.picture == 8) return vanish(m);
        if (m.picture != 7) return;
        m.mode |= Below;
        Creature &other = g.creatures[1];
        other.flags &= ~(Free | Object);
        other.place = other.target = m.place;
        other.life = other.lifeMax;
        other.action = 3 << 3;
        other.wait = 2;
        other.picture = 9;
        other.pace = 1;
        if (++other.program == 13) { other.program = 11; other.pace = 2; }
        return;
    }
    if (doing(m) == Pauses) {
        m.picture = nextPhase(m);
        if (!m.picture) m.action &= 0xC0;
        return;
    }
    m.picture = 0;
    if (m.action & 7) { const u8 before = m.action; step(g, m, 0); m.picture |= (before + 1) & 3; return; }
    if (lowRandom(g) < 0x30) { m.picture = 1; m.action |= Pauses << 3; return; }
    if (heightAt(g, m.place) == Grass) { m.action |= Grows << 3; m.picture = 4; return; }
    m.action &= 0xC0;
    m.mode &= ~HasTurned;
    const u8 exits = aroundOpen(g, m), forward = exits & (Left | Ahead | Right);
    if (!exits) { m.facing = directionToHero(g, m); return; }
    if (!forward) { turnBy(g, m, (randomWord(g) & 2) - 1); return; }
    m.mode |= HasTurned;
    const u8 sides = forward & (Left | Right);
    if (forward != Ahead && (sides == forward || randomWord(g) >= 0xB32F))
        turnBy(g, m, sides == Right ? 1 : sides == Left ? -1 : randomWord(g) < 0x7FFD ? 1 : -1);
    flyOn(g, m);
    m.picture |= 1;
}

// ---- maps 33 and 50

// A rock that rolls through the halls on a route; the squares and turns are a list among the game's data.
void rollingRock(Game &g, Creature &m) {
    struct Turning { u16 place; u8 turn, unused; };
    const auto *turnings = reinterpret_cast<const Turning *>(g.memory + 0x211D);
    auto text = [&](u16 at) { return u16(g.memory[at] | g.memory[at + 1] << 8); };
    g.looker = g.address(&m);
    u8 &way = g.events[2], &told = g.events[3];
    if (g.quakeTime) g.quakeTime--;
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    if (phaseOf(m)) { step(g, m, 0); m.facing++; return; }
    auto goes = [&](u8 turn) { step(g, m, turn); m.facing = (m.facing + 1) & 3; };
    const u16 at = word(m.place);
    switch (at) {
    case 0x5818:
        if (way != 2) break;
        put(g, 0x1605, 0x44, 0x1C, 5);
        g.quakeTime = 3;
        return goes(2);
    case 0x5814: return goes(2);
    case 0x5810:
        if (m.picture == 3) { vanish(m); g.out->message(0x21AB); return; }
        m.facing = 2;
        if (m.picture) m.picture = 3; else m.picture = m.wait = 2;
        return;
    case 0x601C:
        if (way == 1) { told ^= 1; g.out->message(text(0x2145 + 2 * told)); }
        else if (way == 2) g.out->message(0x2183);
        break;
    }
    for (int i = 0; i < 10; i++) if (turnings[i].place == at) return goes((turnings[i].turn + m.facing) & 3);
}
// A bar that swings out and back over two squares: twenty frames. What it hits it throws aside.
void swingingBar(Game &g, Creature &m) {
    struct Look { u8 own, near, far; bool nearSeen, farSeen; u8 hits; };          // hits: 1 near, 2 far
    static constexpr Look Swing[20] = {
        {0, 0, 0, false, false, 0}, {1, 4, 0, false, false, 0}, {2, 5, 0, true, false, 1}, {3, 6, 0, true, false, 0}, {2, 7, 0, true, false, 0},
        {3, 8, 4, true, false, 0}, {2, 9, 5, true, true, 2}, {3, 10, 6, true, true, 0}, {2, 9, 7, true, true, 0}, {3, 10, 6, true, true, 0},
        {2, 9, 5, true, true, 0}, {3, 8, 4, true, false, 0}, {2, 7, 0, true, false, 0}, {3, 6, 0, true, false, 0}, {2, 5, 0, true, false, 0},
        {1, 4, 0, false, false, 0}, {0, 0, 0, false, false, 0}, {0, 0, 0, false, false, 0}, {0, 0, 0, false, false, 0}, {0, 0, 0, false, false, 0}};
    if (m.life && ++m.wait >= 20) m.wait = 0;
    auto piece = [&](u8 quarters) -> Creature & {
        Creature &e = newEffect(g, m);
        e.program = e.wait = Afterimage;
        e.place = e.target = ahead(g, m.place, m.facing & 3, quarters);
        return e;
    };
    Creature &far = piece(8), &near = piece(4);
    const Look &l = Swing[m.wait % 20];
    if (l.hits) {
        const Creature &e = l.hits == 1 ? near : far;
        if ((same(g.hero.place, e.place) || same(g.hero.target, e.place)) && doing(g.hero) != Falling) {
            harm(g, g.hero, e.power());
            playSound(g, 3, 5);
            knockHero(g, e.facing);
        }
    }
    auto show = [](Creature &e, bool seen) { e.flags = seen ? e.flags & ~Passive : e.flags | Passive; };
    show(near, l.nearSeen);
    show(far, l.farSeen);
    m.picture = l.own;
    near.picture = l.near;
    far.picture = l.far;
}

// ---- map 53: two that go round and send a beam as far as the next wall. The map shows on which square they are

void mark(Game &g, u16 where, u8 how) { g.seen[cellOf(place(where))] = how; }
void shootsBeam(Game &g, Creature &m, u8 frames) {
    m.wait = 0;
    const u8 phase = (m.action + 1) & 7;
    m.action = (m.action & 0xF8) | phase;
    switch (phase) {
    case 0: m.action &= 0xC0; m.picture = 0; return;
    case 1: case 2: case 5: case 6: m.picture++; return;
    case 3: case 7: m.picture--; return;
    }
    m.picture = 8;
    const Place from = m.place;
    while (!cliffAhead(g, m, m.facing)) {
        squareAhead(g, m, m.facing, m.place);
        Creature &e = missile(g, m, 6, 12);
        e.setPower(mind(m));
        e.target = m.place;
        e.wait = frames;
    }
    m.place = from;
    playSound(g, 0x26, 4);
}
void patrols(Game &g, Creature &m, bool alongWalls, u16 leftover) {
    if (!m.life && !(m.state & (WasHit | HitHard))) {
        const u16 last = m.magic;
        m.magic = leftover;
        mark(g, last, 7);
        g.events[4] = 1;
        return die(g, m);
    }
    if (!ready(m, Frozen)) return;
    if (doing(m) == Striking) return shootsBeam(g, m, alongWalls ? 4 : 5);
    m.picture = (m.picture + 1) & 3;
    if (m.picture == 3) m.picture = 1;
    if (m.action & 7) {
        step(g, m, 0);
        if (m.action & 7) return;
        mark(g, word(m.target), 15);
        const u16 last = m.magic;
        m.magic = word(m.target);
        mark(g, last, 7);
        g.events[4] = 1;
        return;
    }
    u8 direction;
    if (seesHeroNear(g, m, 16, direction) && (!alongWalls || lowRandom(g) >= 0x40)) {
        m.facing = direction;
        begin(m, Striking);
        m.wait = 0;
        m.picture = 3;
        return;
    }
    if (alongWalls) {                         // up and down through all columns, and the same way back
        constexpr u8 Back = 0x20, Aside = 0x40;               // condition
        if (word(m.place) == 0) m.condition = (m.condition & ~Back) | Aside;
        if (word(m.place) == 0x7C7C) m.condition |= Back | Aside;
        const bool atEnd = m.place.y == 0 || m.place.y == 0x7C;
        if (atEnd && !(m.condition & Aside)) {
            m.condition |= Aside;
            m.facing = m.condition & Back ? 3 : 1;
        } else {
            if (atEnd) m.condition &= ~Aside;
            m.facing = m.place.x & 4 ? 0 : 2;
        }
    } else {
        const u16 luck = randomWord(g);
        if (u8(luck) <= 0x30) m.facing = (m.facing + (luck & 0x8000 ? -1 : 1)) & 3;
        for (Place p; !squareAhead(g, m, m.facing, p);) m.facing = (m.facing + 1) & 3;
    }
    advance(g, m, 0);
}

// ---- map 58: the great one. Its life is shared by all its pieces; the numbers are kept among the game's data

struct Great {
    u16 &stage, &struck, &head;
    const u16 *stages;
    explicit Great(Game &g) : stage(at(g, 0x21F6)), struck(at(g, 0x21F8)), head(at(g, 0x21FC)), stages(&at(g, 0x21DC)) {}
    static u16 &at(Game &g, u16 where) { return *reinterpret_cast<u16 *>(g.memory + where); }
};
constexpr int LastPiece = 14;

void guardingHand(Game &g, Creature &m) {
    g.looker = g.address(&m);
    if (m.flags & Object) {
        const u8 picture = (g.events[4] + 1) & 3;
        m.picture = (picture == 3 ? 1 : picture) | 4;
        return;
    }
    if (dead(g, m)) return;
    m.state &= ~Frozen;
    if (!(--m.wait & 0x80)) return;
    m.wait = 0;
    auto ray = [&](u8 picture) -> Creature & {
        Creature &e = newEffect(g, g.boltTemplate);
        e.kind = 0x26;
        e.program = e.wait = Afterimage;
        e.facing = m.facing;
        e.place = ahead(g, m.place, m.facing & 3, 4);
        e.picture = picture;
        return e;
    };
    if (doing(m) == Striking) {
        const u8 phase = nextPhase(m);
        if (phase) m.picture = 3;
        if (phase == 3) { ray(0); return; }
        if (phase == 2) { ray(1).wait = 2; m.wait = 1; return; }
        if (phase == 1) {
            ray(0);
            Creature *prey = preyAhead(g, m);
            if (!prey) return;
            harm(g, *prey, prey->state & Shielded ? 15 : 30);
            playSound(g, 12, 5);
            Creature &e = ray(0);
            e.program = 20;
            e.kind = 0x36;
            if (prey == &g.hero && prey->life) knockHero(g, m.facing);
            return;
        }
        m.action &= 0xC0;
    }
    m.picture = g.memory[u16(0x225F + g.events[6] * 24 + m.facing * 2)];
}
void greatPiece(Game &g, Creature &m) {
    enum : u8 { Rests = 1, Follows = 2, Dives = 3, Comes = 4 };
    Great all(g);
    g.looker = g.address(&m);
    if (const u16 lost = m.caster - m.life) {                 // what hits one hits the first
        all.struck = g.address(&m);
        harm(g, g.creatures[1], lost);
        m.life = m.caster;
    }
    m.state &= ~Frozen;
    if (!(--m.wait & 0x80)) return;
    m.wait = m.pace;
    m.picture = g.events[6];
    const u8 hidden = g.hiddenTime;
    g.hiddenTime = 0;
    Creature *prey = preyAt(g, m.place);
    g.hiddenTime = hidden;
    if (prey && prey->life) harm(g, *prey, 40);
    auto rests = [&] { m.action = (m.action & 0xF8) | ((m.action + 1) & 3); };
    auto settles = [&] { begin(m, Rests); rests(); };
    switch (doing(m)) {
    case Rests: return rests();
    case Follows: {
        const u8 way = eightWays(m.place, m.target);
        if (way == 0xFF) return settles();
        m.facing = way;
        m.place = m.place + g.steps[way];
        return;
    }
    case Dives:
        if (const u8 phase = nextPhase(m, 7)) { m.picture = 0x20 + phase; m.wait = 0; return; }
        m.wait = 4;
        m.place = m.target;
        m.picture = 0x26;
        m.action = Comes << 3;
        return;
    case Comes:
        if (const u8 phase = nextPhase(m)) { m.picture = 0x24 - phase; m.wait = 0; return; }
        m.flags &= ~(Object | Passive);
        return settles();
    }
    const u8 phase = (m.action + 1) & 3;
    if (!phase) { m.place = m.target; m.action &= 0xC0; return; }
    m.action = (m.action & 0xF8) | phase;
    const u8 way = eightWays(m.target, g.creatureAt(all.head).target);
    if (way == 0xFF) return;
    m.facing = way;
    m.place = ahead(g, m.target, way, phase == 1 ? 1 : 2);
}
void greatLife(Game &g, Creature &m) {        // at certain points one piece falls off, and the others curl up
    if (m.life == m.caster) return;
    Great all(g);
    m.caster = m.life;
    if (const u16 next = all.stages[all.stage]; m.life <= next) {
        m.caster = next;
        all.stage++;
        g.creatureAt(all.struck).flags |= Free;
        playSound(g, 0x1E, 10);
        int last = LastPiece;
        while (last > 1 && g.creatures[last].flags & Free) last--;
        if (last == 1) {                      // that was the last one
            showGauge(g, m);
            g.out->fadeMusic(4);
            playSound(g, 0x1E, 10);
            g.worldPause = 0xB4;
            g.out->waitFaded();
            g.out->waitFrame();
            g.hero.wait = 1;
            g.own.floor.music = 45;
            g.events[8] = 1;
            return;
        }
        Creature &head = g.creatures[last];
        head.target = g.creatureAt(all.head).target;
        head.program = 13;
        all.head = g.address(&head);
        const Place *curl = reinterpret_cast<const Place *>(g.memory + 0x22BE);
        for (int i = last - 1; i > 1 && i >= last - 12; i--)
            if (!(g.creatures[i].flags & Free)) g.creatures[i].target = head.target + *curl++;
        for (Creature *c = g.creatures + 2; c <= g.creatures + LastPiece; c++)
            if (!(c->flags & Free)) { c->action = 2 << 3; c->wait = 0; c->flags |= Object; }
    }
    const u16 life = m.caster;
    for (Creature *c = g.creatures + 1; c <= g.creatures + LastPiece; c++) if (!(c->flags & Free)) c->life = c->caster = life;
    showGauge(g, m);
}
}

bool mapFighter(Game &g, Creature &m, int name, u16 leftover) {
    switch (name) {
    case 711: case 712: changer(g, m); break;
    case 713: changerCrawls(g, m); break;
    case 812: bird(g, m); break;
    case 914: tracer(g, m); break;
    case 1611: thrownThing(g, m, {0x081E, 0x0F1D, 8}); break;
    case 1811: thrownThing(g, m, {0x1917, 0x1D18, 6}); break;
    case 1813: sleeper(g, m); break;
    case 3311: rollingRock(g, m); break;
    case 3414: restless(g, m); break;
    case 3713: spinningBlade(g, m); break;
    case 4912: thrower(g, m); break;
    case 5011: swingingBar(g, m); break;
    case 5311: patrols(g, m, true, leftover); break;
    case 5313: patrols(g, m, false, leftover); break;
    case 5614: burning(g, m, HalvesFire, true); break;
    case 5615: burning(g, m, HalvesBeam, false); break;
    case 5616: slowBolt(g, m); break;
    case 5715: seeker(g, m); break;
    case 5812: guardingHand(g, m); break;
    case 5814: greatPiece(g, m); break;
    case 5816: greatLife(g, m); break;
    default: return false;
    }
    return true;
}
}
