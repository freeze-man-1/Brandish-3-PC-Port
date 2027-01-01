// What the actors in the dungeon scenes do by themselves, and the little functions that the scripts call.
#include "memories.h"

namespace films {

namespace {
constexpr u8 Struck = 1, Rising = 2, Vanishing = 3, Turning = 4, TurningBack = 5;     // doing(): of the fighter
constexpr u16 Plain = 0x6570, Fire = 0x6628, Friend = 0x6656;                         // models of new actors
inline bool turnOver(u8 &wait) { return --wait & 0x80; }                              // its time is up
inline void rest(Actor &a) { a.action &= 0xC0; }
inline void nextPhase(Actor &a, u8 phase) { a.action = u8((a.action & 0xF8) | phase); }
inline void leave(Actor &a) { a.flags |= Actor::Free; }
}

void Memories::actAll() {
    if (d.byte(0x814)) return;
    for (int i = 46; i >= 0; i--) {
        Actor &a = actor(u16(0xC00 + i * sizeof(Actor)));
        if (!(a.flags & Actor::Free)) act(a);
    }
}
void Memories::act(Actor &a) {
    switch (a.program) {
    case 1: showOnce(a); break;
    case 3: case 9: missile(a); break;
    case 6: fire(a); break;
    case 7: a.picture++; if (!--a.wait) leave(a); break;
    case 8: bolt(a); break;
    case 10: arrow(a); break;
    case 11: stroller(a); break;
    case 12: if (a.flags & 8) actor(0xD14).picture = u8(a.phase()); break;
    case 13: fighter(a); break;
    case 14: if (++a.picture >= 3) { a.picture = 4; a.program = 3; } break;
    case 15: soldier(a); break;
    case 16: shadow(a); break;
    case 17: beastBody(a); break;
    case 19: beastHead(a); break;
    case 20: if (++a.picture == 4) leave(a); break;
    case 21: burst(a); break;
    case 22: spirit(a); break;
    case 23: familiar(a); break;
    case 24: guest(a); break;
    }
}

void Memories::placeEffect(Actor &e, u8 kind, u8 picture, u8 program, u8 wait, Spot at, u8 facing) {
    e.kind = kind;
    e.picture = picture;
    e.program = program;
    e.wait = wait;
    e.place = e.target = at;
    e.facing = facing;
}

void Memories::showOnce(Actor &a) {
    d.word(0xC886) = address(a);
    a.look &= u8(~Actor::Posing);
    const u8 left = u8(a.wait - 1);
    if (!left) leave(a);
    else if (left < 0x80) a.wait = left;
}

void Memories::stroller(Actor &a) {
    d.word(0xC886) = address(a);
    if (!turnOver(a.wait)) return;
    a.wait = a.pace;
    a.look &= u8(~Actor::Posing);
    a.picture = 0;
    if (a.action & 7) { tryStep(a, 0); a.picture = a.action & 1; return; }
    a.state &= u8(~Actor::HasTurned);
    if (wander(a) == Walk::Moved) a.picture = 1;
}

// ---- things that fly

void Memories::missile(Actor &a) {
    if (!(a.moving & 0x40)) {
        if (a.moving & 0x20) a.picture = u8((a.picture & 0xFC) | ((a.picture + 1) & 3));
        else a.picture ^= a.program == 9 ? 4 : 1;
    }
    const bool along = a.facing == view();
    if (!along || !a.phase()) {
        const Spot p = along ? a.place : a.target;
        if (shut(p, flyLimit())) return leave(a);
        if (!a.phase() && !along && shut(a.place + ahead(a.facing) * 4, flyLimit())) return leave(a);
    }
    step(a, 0);
    Actor *victim = touching(a);
    if (victim) step(a, 0);
    else {
        step(a, 0);
        if (!(victim = touching(a))) return;
    }
    hit(a, *victim);
    if (a.program == 9 || a.kind >= 0x18) leave(a);
}
void Memories::bolt(Actor &a) {                    // the same, a quarter of a square at a time
    a.picture ^= 1;
    const bool along = a.facing == view();
    if (!along || !a.phase()) {
        const Spot p = along ? a.place : a.target;
        if (shut(p, flyLimit())) return leave(a);
        if (!a.phase() && !along && shut(a.place + ahead(a.facing) * 4, flyLimit())) return leave(a);
    }
    step(a, 0);
    if (touching(a)) leave(a);
}
void Memories::arrow(Actor &a) {
    const Spot next = a.place + ahead(a.facing) * 4;
    if (shut(next, flyLimit())) return leave(a);
    Actor *victim = touching(a);
    a.place = a.target = next;
    if (!victim) victim = touching(a);
    if (victim && !(victim->flags & Actor::Unreal)) hit(a, *victim);
}
// Burns on a square; in the fifth memory of a hero a small flame springs off when it hits.
void Memories::fire(Actor &a) {
    Actor *const victim = touching(a);
    if (victim && !(victim->flags & Actor::Unreal) && !(a.wait & 1)) {
        d.byte(0x6555) = 0;
        if (!(victim->traits & 0x80)) hit(a, *victim), d.byte(0x6555) = 0;
        if (d.word(0x6483) == 5 && a.action != 1) {
            Actor &e = newEffect(address(a));
            e.picture = 4;
            e.wait = 4;
            e.program = 7;
            step(e, random() & 3);
            a.action = 1;
        }
    }
    a.picture ^= 1;
    if (!--a.wait) leave(a);
}

// ---- the fighter with a sword (program 13)

void Memories::trace(Actor &a, u8 wait) {          // a light in front of it
    placeEffect(newEffect(), 0x2C, a.picture, 1, wait, a.place + ahead(view()) * 4, a.facing);
}
void Memories::fighter(Actor &a) {
    if (a.clock) --a.clock;
    d.word(0xC886) = address(a);
    if (a.picture == 15 && a.look & Actor::Leaping) return fighterVanishes(a);
    if (!turnOver(a.wait)) return;
    a.wait = a.pace;
    a.look &= u8(~(Actor::Posing | Actor::Leaping));
    const u8 seventh = (a.action + 1) & 7;
    if (a.doing() >= Struck && a.doing() <= TurningBack) a.wait = 0;
    switch (a.doing()) {
    case Struck: {
        const u8 phase = (a.action + 1) & 3;
        if (phase) { nextPhase(a, phase); a.picture = phase + 4; }
        else { a.picture = 0; rest(a); }
        return;
    }
    case Rising:
        a.picture = 0;
        if (a.action & 7) { tryStep(a, 0); a.picture = 15; }
        else rest(a);
        return;
    case Vanishing:
        if (++a.picture > 0x13) return leave(a);
        if (a.picture > 0x11) return;
        if (a.picture < 0x10) a.picture = 0x10;
        return trace(a, 1);
    case Turning:                                  // round and round, and then it is another one
        if (!seventh) { a.picture = 12; a.program = 15; a.pace = 5; rest(a); return; }
        nextPhase(a, seventh);
        if (seventh >= 4) a.picture = seventh + 4;
        else { a.facing = (a.facing + 1) & 3; a.picture = 0; }
        return;
    case TurningBack:
        if (!seventh) { a.picture = 0; rest(a); return; }
        nextPhase(a, seventh);
        if (seventh <= 3) a.picture = u8(11 - seventh);
        else { a.facing = (a.facing - 1) & 3; a.picture = 0; }
        return;
    }
    a.picture = 0;
    if (const u8 phase = a.action & 7) { tryStep(a, 0); a.picture = (phase + 1) & 3; return; }
    fighterRests(a);
}
// It leaps away and leaves its shape behind, which fades.
void Memories::fighterVanishes(Actor &a) {
    rest(a);
    a.picture = 15;
    a.look &= u8(~Actor::Leaping);
    Actor &shape = newEffect(address(a));
    a.action |= Rising << 3;
    a.state &= u8(~Actor::HasTurned);
    if (wander(a) == Walk::TurnedAtCorner) { a.state &= u8(~Actor::HasTurned); tryStep(a, 0); }
    a.facing = shape.facing;
    a.wait = 0;
    shape.action |= Vanishing << 3;
    shape.wait = 3;
    shape.flags |= Actor::Unreal;
    shape.traits |= 0xF0;
    trace(shape, 4);
}
void Memories::fighterRests(Actor &a) {
    auto walk = [&] {
        a.state &= u8(~Actor::HasTurned);
        const Walk w = wander(a);
        if (w == Walk::Turned) return;
        if (w == Walk::TurnedAtCorner) tryStep(a, 0);
        a.picture |= 1;
    };
    if (const u8 around = preyAround(a)) {
        if (around & 2) {
            if (u8(random()) < 0x40) return walk();
            a.look |= Actor::Leaping;
            a.picture = 14;
            return;
        }
        if (around & 8) return walk();
        return turnTo(a, around);
    }
    if (d.byte(0x6458)) return walk();
    const bool inLine = a.place.x == hero().place.x || a.place.y == hero().place.y;
    if (!inLine || !seesHero(a)) return walk();
    const u8 direction = towardsHero(a);
    if (a.facing != direction) {
        a.facing = u8((a.facing ^ 2) == direction ? (direction + 1) & 3 : direction);
        return;
    }
    if (u8(random()) >= 0x40) {
        fighterShoots(a);
    } else {
        if (a.clock) return walk();
        a.clock = 0x22;
        if (a.facing != towardsHero(a)) return walk();
        u16 at = 0xC5C;                            // seven at once, side by side
        auto shot = [&](Step by) {
            Actor &e = actor(at);
            at += sizeof(Actor);
            e.action = 0;
            e.moving |= 0x20;
            placeEffect(e, 0x44, 0, 3, e.wait, a.place + by, a.facing);
            e.power = u16(a.strength);
            e.flags &= u8(~Actor::Free);
            e.state |= Actor::OnFloor;
        };
        const Step left = aslant(((a.facing - 1) & 3) + 4), right = aslant(a.facing + 4);
        shot(left * 4);
        shot(left * 8);
        shot(ahead(a.facing) * 8);
        shot(right * 4);
        shot(right * 8);
    }
    rest(a);
    a.action |= Struck << 3 | 1;
    a.wait = 1;
    a.picture = 4;
}
void Memories::fighterShoots(Actor &a) {
    Actor &e = newEffect();
    placeEffect(e, 0x3E, 0, 14, e.wait, a.place, a.facing);
    e.power = u16(a.strength >> 2);
    e.flags |= Actor::NotThere;
    tryStep(e, 0);
    tryStep(e, 0);
}

// ---- program 15: goes straight for the hero

void Memories::soldier(Actor &a) {
    d.word(0xC886) = address(a);
    if (!turnOver(a.wait)) return;
    a.wait = 0;
    a.look &= u8(~(Actor::Between | Actor::Posing));
    a.picture = 12;
    if (const u8 phase = u8(a.phase())) {
        tryStep(a, 0);
        a.picture |= (phase + 1) & 1;
        return;
    }
    a.state &= u8(~Actor::HasTurned);
    if (turnOver(a.pace)) {                        // that is enough, back to the other form
        rest(a);
        a.action |= TurningBack << 3;
        a.program = 13;
        a.pace = 1;
        a.wait = 1;
        return;
    }
    const u8 direction = towardsHero(a);
    if (a.facing != direction) { a.facing = direction; return; }
    tryStep(a, 0);
    a.picture |= 1;
}

// ---- program 16: a shadow, which sends rows of fire

void Memories::shadowFires(Actor &a, u8 kind, u8 picture, u8 wait, u16 power) {
    a.wait = 0;
    a.target = a.place;
    for (int i = 0; i < 6; i++) {
        const Spot next = a.place + ahead(a.facing) * 4;
        if (shut(next, flyLimit())) break;
        a.place = next;
        Actor &e = newEffect();
        placeEffect(e, kind, picture, 6, wait, next, a.facing);
        e.place = next + ahead(a.facing) * 2;
        e.power = power;
        e.action = 0;
    }
    a.place = a.target;
}
void Memories::shadow(Actor &a) {
    const u8 phase = (a.action + 1) & 3;
    switch (a.doing()) {
    case 2:
        rest(a);
        a.action |= 0x1C;
        a.pose = 12;
        return shadowFires(a, 0x2F, 1, 4, u16(a.strength + (a.strength >> 3)));
    case 4:
        rest(a);
        a.action |= 0x18;
        a.pose = 6;
        return shadowFires(a, 0x2D, 0, 8, a.strength);
    case 3: {
        const u8 seventh = (a.action + 1) & 7;
        if (seventh) { nextPhase(a, seventh); a.pose ^= 1; }
        else { rest(a); a.pose = 0; }
        return;
    }
    case 5:
        if (phase) { nextPhase(a, phase); a.pose = u8((phase & 1) + 2); }
        else { rest(a); a.pose = 0; a.wait = 0; }
        return;
    case 6: {
        if (phase) { nextPhase(a, phase); a.pose = 9; a.wait = 0; return; }
        rest(a);
        a.pose = 0;
        Actor &e = newEffect();
        placeEffect(e, 0x31, 1, 8, e.wait, a.place + ahead(a.facing) * 4, a.facing);
        e.action = 0;
        return;
    }
    default: a.pose ^= 1;
    }
}

// ---- programs 17 and 19: a beast of many parts; DS:1782 and 1783 tell its pose

void Memories::beastBody(Actor &a) {
    u8 &breath = d.byte(0x1782), &pose = d.byte(0x1783);
    d.word(0xC886) = address(a);
    breath = (breath + 1) & 3;
    a.picture = breath == 3 ? 1 : breath;
    if (a.doing() == 1) {
        const u8 phase = (a.action + 1) & 3;
        rest(a);
        pose = phase;
        if (phase) a.action |= 8 | phase;
        return;
    }
    pose = (pose + 1) & 3;
    if (a.phase()) return;
    for (int i = 0; i < 4; i++) {
        Actor &head = actor(u16(0xC00 + i * sizeof(Actor)));
        if (head.flags & Actor::Unreal || head.doing() || !(preyAround(head) & 2) || !preyAhead(head)) continue;
        a.action = 8;
        head.wait = 4;
        head.action = 8;
        head.picture = 2;
    }
}
Actor &Memories::beastFlame(Actor &a, u8 picture) {
    Actor &e = newEffect();
    e.kind = 0x26;
    e.program = 1;
    e.wait = 1;
    e.facing = a.facing;
    e.place = a.place + ahead(a.facing) * 4;
    e.picture = picture;
    return e;
}
void Memories::beastHead(Actor &a) {
    d.word(0xC886) = address(a);
    if (a.flags & Actor::Unreal) {
        const u8 next = (d.byte(0x1782) + 1) & 3;
        a.picture = (next == 3 ? 1 : next) | 4;
        return;
    }
    a.look &= u8(~Actor::Posing);
    if (!turnOver(a.wait)) return;
    a.wait = 0;
    if (a.doing() == 1) {
        const u8 phase = (a.action + 1) & 3;
        if (phase) {
            nextPhase(a, phase);
            a.picture = 3;
            if (phase == 2) { beastFlame(a, 1).wait = 2; a.wait = 1; }
            else beastFlame(a, 0);
            if (phase != 1) return;
            if (Actor *const prey = preyAhead(a)) {
                prey->look |= Actor::WasHit;
                Actor &e = beastFlame(a, 0);
                e.program = 20;
                e.kind = 0x36;
            }
            return;
        }
        rest(a);
    }
    a.picture = d.byte(u16(0x80D9 + d.byte(0x1783) * 24 + a.facing * 2 + 1));
}

// ---- programs 21 to 24

void Memories::burst(Actor &a) {
    switch (a.doing()) {
    case 1: {
        a.action = u8(a.action + 1);
        const u8 phase = a.action & 3;
        if (phase == 1 || phase == 2) { a.picture = phase + 8; return; }
        if (!phase) return;
        a.kind = 0x34;                             // it bursts into four spirits
        a.program = 22;
        a.picture = 0;
        a.wait = 10;
        for (u8 way = 0; way < 4; way++) {
            Actor &e = newEffect(address(a));
            e.facing = way;
            e.action = 0;
            step(e, 0);
        }
        a.kind = 0x3E;
        a.action = 2 << 3;
        a.program = 21;
        a.wait = 20;
        return;
    }
    case 2:
        a.picture ^= 1;
        if (a.phase()) return tryStep(a, 0);
        if (turnOver(a.wait)) return leave(a);
        if (!preyAround(a)) wander(a);
        return;
    default:
        if (++a.picture <= 8) return;
        a.picture = 5;
        if (turnOver(a.wait)) a.action = 1 << 3;
    }
}
void Memories::spirit(Actor &a) {                  // flies after the hero
    d.word(0xC886) = address(a);
    a.picture ^= 1;
    if (!(a.action & 7)) {
        if (turnOver(a.wait)) return leave(a);
        a.facing = towardsHero(a);
        if (shut(a.place + ahead(a.facing) * 4, flyLimit())) return leave(a);
    }
    step(a, 0);
    Actor *const victim = touching(a);
    if (!victim || (victim != &hero() && victim != &actor(Companions) && victim != &actor(u16(Companions + sizeof(Actor))))) return;
    victim->look |= Actor::WasHit;
    leave(a);
}
void Memories::familiar(Actor &a) {
    d.word(0xC886) = address(a);
    if (!turnOver(a.wait)) return;
    a.wait = 0;
    if (!u16(--a.life)) return leave(a);
    a.picture = 0;
    if (a.phase()) {
        step(a, 0);
        a.picture = u8(a.phase());
        if (a.picture == 3) a.picture = 1;
        return;
    }
    a.state &= u8(~Actor::HasTurned);
    const Walk w = wander(a);
    if (w == Walk::Turned) return;
    if (w == Walk::TurnedAtCorner && !shut(a.place + ahead(a.facing) * 4, walkLimit())) step(a, 0);
    a.picture++;
}
void Memories::guest(Actor &a) {
    d.word(0xC886) = address(a);
    if (!turnOver(a.wait)) return;
    a.wait = 0;
    if (u16(--a.life) & 0x8000) return leave(a);
    a.look &= u8(~(Actor::Posing | Actor::Leaping));
    if (a.doing() == 2) {
        if (a.phase()) {
            Actor &e = newEffect(address(a));
            e.program = 1;
            e.wait = 1;
            return tryStep(a, 0);
        }
        a.action = 0;
    } else {
        a.picture = 0;
        if (a.phase()) { tryStep(a, 0); a.picture = a.action & 1; return; }
    }
    a.state &= u8(~Actor::HasTurned);
    const Walk w = wander(a);
    if (w == Walk::Turned) return;
    if (w == Walk::TurnedAtCorner) tryStep(a, 0);
    a.picture++;
}

// ---- what holds in each stage, once a step

void Memories::stageRule() {
    switch (d.word(0x76CC)) {
    case 0xD6C4: ringOfGuards(); break;
    case 0xD862: twoAtOnce(); break;
    case 0xDA14: threeSnakes(); break;
    case 0xDBC7: bigBeast(); break;
    }
}

// Two rows of three and a pair stand beside their leaders.
void Memories::ringOfGuards() {
    if (d.byte(0x645D)) d.byte(0x645D)--;
    const Actor &first = actor(0xC8A);
    if (first.flags & Actor::Free) {
        for (int i = 0; i < 8; i++) leave(actor(u16(0xC00 + i * sizeof(Actor))));
        return;
    }
    auto beside = [&](u16 to, const Actor &leader, int turn, u8 picture, Spot from) {
        Actor &a = actor(to);
        a.place = a.target = from + ahead(leader.facing + turn) * 4;
        a.look = leader.look;
        a.picture = picture;
        a.facing = leader.facing;
    };
    beside(0xC5C, first, 1, first.picture, first.place);
    beside(0xCB8, first, -1, first.picture, first.place);
    Actor &second = actor(0xD14);
    Spot at = first.place;
    if (second.picture == 5) {                     // it lunges forward and comes back
        static constexpr int far[] = {1, 4, 8, 4, 2, 1, 1, 1};
        at = at + ahead(view()) * far[second.action & 7];
    }
    second.place = second.target = at;
    second.facing = first.facing;
    second.look = first.look;
    beside(0xCE6, second, 1, second.picture, second.place);
    beside(0xD42, second, -1, second.picture, second.place);
    Actor &third = actor(0xC00);
    if (third.flags & Actor::Free) return;
    const bool low = third.picture == 2;
    third.place = third.target = second.place + ahead(second.facing) * 2 + (low ? Step{0, 0} : ahead(second.facing - 1) * 2);
    third.look = second.look;
    third.facing = second.facing;
    beside(0xC2E, second, low ? 0 : 1, third.picture, third.place);
}

void Memories::twoAtOnce() {
    const Actor &a = actor(0xC00);
    Actor &other = actor(0xC2E);
    if (a.flags & Actor::Free) return leave(other);
    other.look = a.look;
    other.picture = a.picture;
    other.facing = a.facing;
    other.place = a.place + ahead(view()) * 4;
}

// A head, three parts beside it, and five links to where the body begins.
void Memories::threeSnakes() {
    static constexpr struct { u16 head, body; } snakes[] = {{0xCE6, 0x5C0D}, {0xE84, 0x600D}, {0x1022, 0x640D}};
    for (const auto &s : snakes) { actor(s.head).clock = s.body; snake(&actor(s.head)); }
}
void Memories::snake(Actor *head) {
    if (head->flags & Actor::Free) return;
    const u8 *pictures = d.at(u16(0x7F76 + head->pose));
    head->picture = pictures[0];
    for (int i = 0; i < 3; i++) {
        static constexpr int turn[] = {0, 1, 3};
        Actor &part = head[1 + i];
        part.place = head->place + ahead(head->facing + turn[i]) * 3;
        part.look = head->look;
        part.picture = pictures[i ? 32 : 16];
    }
    const Spot body = {head->clock.low, head->clock.high};
    const Step apart = {std::int8_t(head->place.y - body.y), std::int8_t(head->place.x - body.x)};
    for (int n = 1; n <= 5; n++) {
        Actor &link = head[-n];
        const u16 away = u16(u8(apart.y * n / 6) | u8(apart.x * n / 6) << 8);
        const u16 place = u16((head->place.y | head->place.x << 8) - away);           // two numbers in one, a borrow goes over
        link.place = {u8(place), u8(place >> 8)};
        link.target = {u8((link.place.y & 0xFC) + (link.place.y & 2) * 2), u8((link.place.x & 0xFC) + (link.place.x & 2) * 2)};
        if (link.target == head->place) link.flags |= Actor::NotThere;
        else link.flags &= u8(~Actor::NotThere);
    }
}

void Memories::bigBeast() {
    const Actor &body = actor(0xE28);
    auto part = [&](int i) -> Actor & { return actor(u16(0xC00 + i * sizeof(Actor))); };
    for (int i = 0; i < 12; i++) {
        const u16 entry = u16(body.facing * 24 + i * 2);
        const u8 *const by = d.at(u16(0x8079 + entry));
        part(i).place = {u8(body.place.y + by[0]), u8(body.place.x + by[1])};
        part(i).target = {u8(body.target.y + by[0]), u8(body.target.x + by[1])};
        part(i).facing = d.byte(u16(0x80D9 + entry));
    }
    for (int i = 0; i < 4; i++) part(8 + i).picture = d.byte(u16(0x80D9 + d.byte(0x1783) * 24 + i * 2 + 1));
    u8 look = 0;
    for (int i = 0; i < 4; i++) if (!(part(i).flags & (Actor::Free | Actor::Unreal))) look |= part(i).look;
    for (int i = 0; i < 13; i++) part(i).look = look;
}

// ---- functions the scripts call

Actor &Memories::effectAtHero(u8 kind, u8 picture, u8 program, u8 wait, int steps) {
    Actor &e = newEffect();
    placeEffect(e, kind, picture, program, wait, hero().place, view());
    while (steps--) step(e, 0);
    return e;
}
void Memories::burstOfFour(Actor &who, u8 kind, u8 picture) {
    for (u8 way = 3; way < 4; way--) {
        Actor &e = newEffect();
        placeEffect(e, kind, picture, 3, e.wait, who.place, way);
        step(e, 0);
        step(e, 0);
    }
}
void Memories::rowOfFire(Actor &who, bool bigFirst) {
    who.target = who.place;
    auto flame = [&](u8 picture, bool first) {
        const Spot next = who.place + ahead(who.facing) * 4;
        if (shut(next, flyLimit())) return false;
        who.place = next;
        Actor &e = newEffect(Fire);
        placeEffect(e, e.kind, picture, 6, 7, next, who.facing);
        e.power = 0x800;                           // the original takes what happens to be in a register: always this
        if (first) e.traits |= 3;
        else e.action = 0;
        return true;
    };
    bool goesOn = true;
    if (bigFirst) goesOn = flame(0, true);
    for (int i = 0; goesOn && i < 6; i++) goesOn = flame(2, false);
    who.place = who.target;
}
void Memories::scatter(u8 picture) {               // somewhere in front of the hero
    Actor &e = newEffect();
    placeEffect(e, 0x10, picture, 7, 3, hero().place + ahead(hero().facing) * 4, e.facing);
    e.action = 0;
    const u16 r = random();
    e.place = e.place + Step{std::int8_t((r & 2) - 1), std::int8_t((r >> 8 & 2) - 1)};
}

void Memories::sceneFunction(u16 number, Actor &who) {
    const Spot at = hero().place;
    switch (number) {
    case 0x0ECE: fadeOut(); break;
    case 0xD6BE: d.byte(0x6458) = 1; break;
    case 0xD85C: d.byte(0x645D) = 10; break;       // the ground shakes
    case 0xD89C: case 0xD98F: effectAtHero(0, 0x36, 1, 1, 5); break;
    case 0xD8A1: effectAtHero(0, 0x37, 1, 1, 5); break;
    case 0xDCC5: effectAtHero(0, 0x3B, 1, 1, 5); break;
    case 0xDCD0: effectAtHero(0x10, 0, 10, 0, 4); break;
    case 0xDCDB: effectAtHero(0x10, 1, 10, 0, 4); break;
    case 0xDCE6: effectAtHero(0x10, 2, 10, 0, 4); break;
    case 0xD8E7: burstOfFour(who, actor(Plain).kind, 0x16); break;
    case 0xD954: burstOfFour(who, 0x46, 0); break;
    case 0xD91F: {
        Actor &e = newEffect();
        placeEffect(e, 0x40, 0, 3, e.wait, who.place, who.facing);
        step(e, 0);
        step(e, 0);
        break;
    }
    case 0xE33B: case 0xE3AE: {
        Actor &e = newEffect();
        const bool straight = number == 0xE33B;
        placeEffect(e, 0x10, straight ? 3 : 6, straight ? 9 : 3, e.wait, at, hero().facing);
        e.action = 0;
        step(e, 0);
        step(e, 0);
        break;
    }
    case 0xDB38: rowOfFire(who, true); break;
    case 0xDB7C: rowOfFire(who, false); break;
    case 0xDC60: {
        Actor &e = newEffect();
        placeEffect(e, 0x28, 0, 21, 6, actor(0xE28).place, e.facing);
        break;
    }
    case 0xDC86: scatter(1); break;
    case 0xDD31: scatter(3); break;
    case 0xD9D2:
        if (Actor *const c = newCompanion(Friend)) {
            placeEffect(*c, c->kind, 0, 24, c->wait, at, hero().facing);
            c->look |= Actor::WasHit;
            c->life = 100;
            c->action = 0x10;
            step(*c, 0);
            c->picture = 1;
        }
        break;
    case 0xE375:
        if (Actor *const c = newCompanion(Friend)) {
            placeEffect(*c, c->kind, 0, 23, c->wait, at + ahead(hero().facing) * 4, hero().facing);
            c->look |= Actor::WasHit;
            c->state |= 8;
            c->life = 100;
            c->action = 0;
        }
        break;
    }
}
}
