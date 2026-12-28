#include "Roster.hpp"

#include <win/Entity/Entity.hpp>

namespace kronos {
namespace {

using win::Fighting::CharacterData;
using win::Fighting::FighterCollider;
using win::Fighting::HitboxType;
using win::Fighting::InputMotionType;
using win::Fighting::MotionInput;
using win::Fighting::MoveData;
using win::Fighting::MovePriority;
using win::Fighting::MoveProperty;

FighterCollider makeHitbox(const std::string& id,
                           float offX, float offY,
                           float w, float h,
                           int damage, int guardDamage,
                           int stun, int blockStun,
                           float pushback, sf::Vector2f hitVel,
                           int startFrame, int endFrame,
                           int priority,
                           MoveProperty props,
                           const std::string& hitSound = "hit_light") {
    FighterCollider c;
    c.id = id;
    c.type = HitboxType::Hitbox;
    c.offset = {offX, offY};
    c.bounds = sf::FloatRect({0.f, 0.f}, {w, h});
    c.damage = damage;
    c.guardDamage = guardDamage;
    c.stun = stun;
    c.blockStun = blockStun;
    c.pushback = pushback;
    c.hitVelocity = hitVel;
    c.startFrame = startFrame;
    c.endFrame = endFrame;
    c.priority = priority;
    c.properties = props;
    c.hitSound = hitSound;
    return c;
}

MoveData makeStrike(const std::string& id,
                    const std::string& name,
                    int startup, int active, int recovery,
                    int damage, int chip,
                    int stun, int blockStun,
                    float pushback, sf::Vector2f hitVel,
                    float offX, float offY, float w, float h,
                    MovePriority priority,
                    MoveProperty props,
                    const std::string& hitSound,
                    const std::string& cancelTo = "",
                    const std::string& superCancelTo = "super",
                    float lungeSpeed = 0.f,
                    bool airOnly = false) {
    MoveData m;
    m.id = id;
    m.name = name;
    m.displayName = name;
    m.startupFrames = startup;
    m.activeFrames = active;
    m.recoveryFrames = recovery;
    m.totalFrames = startup + active + recovery;
    m.damage = damage;
    m.chipDamage = chip;
    m.guardDamage = chip;
    m.stun = stun;
    m.blockStun = blockStun;
    m.meterGain = (damage >= 85) ? 24 : 14;
    m.priority = priority;
    m.properties = props;
    m.cancelMoveId = cancelTo;
    m.superCancelMoveId = superCancelTo;
    m.canCancel = !cancelTo.empty() || !superCancelTo.empty();
    m.canSuperCancel = !superCancelTo.empty();
    m.isAirOnly = airOnly;
    m.isGroundOnly = !airOnly;
    m.moveSpeed = lungeSpeed;
    m.hitSound = hitSound;
    m.blockSound = "guard";
    m.hitboxes.push_back(makeHitbox(id + "_hb", offX, offY, w, h,
                                    damage, chip, stun, blockStun,
                                    pushback, hitVel,
                                    startup, startup + active,
                                    static_cast<int>(priority), props, hitSound));
    return m;
}

void addDefaultMotions(CharacterData& data) {
    // Double-tap avant / arriere (dash)
    MotionInput df;
    df.type = InputMotionType::DoubleTap;
    df.directions = {6};
    df.maxTime = 0.28f;
    df.resultMoveId = "__dash_fwd";
    data.motions.push_back(df);

    MotionInput db;
    db.type = InputMotionType::DoubleTap;
    db.directions = {4};
    db.maxTime = 0.28f;
    db.priority = 1;
    db.resultMoveId = "__dash_back";
    data.motions.push_back(db);

    // Super Overdrive : 236 + Special (bouton 3)
    MotionInput sup;
    sup.type = InputMotionType::DirectionSequence;
    sup.directions = {2, 3, 6};
    sup.buttons = {3};
    sup.maxTime = 0.42f;
    sup.priority = 10;
    sup.resultMoveId = "super";
    data.motions.push_back(sup);

    // Anti-air DP : 623 + Heavy (bouton 2)
    MotionInput dp;
    dp.type = InputMotionType::DirectionSequence;
    dp.directions = {6, 2, 3};
    dp.buttons = {2};
    dp.maxTime = 0.40f;
    dp.priority = 8;
    dp.resultMoveId = "special_dp";
    data.motions.push_back(dp);

    // Projectile Wave : 236 + Light (1) ou Heavy (2)
    MotionInput qcf1;
    qcf1.type = InputMotionType::DirectionSequence;
    qcf1.directions = {2, 3, 6};
    qcf1.buttons = {1};
    qcf1.maxTime = 0.40f;
    qcf1.priority = 6;
    qcf1.resultMoveId = "special_wave";
    data.motions.push_back(qcf1);

    MotionInput qcf2;
    qcf2.type = InputMotionType::DirectionSequence;
    qcf2.directions = {2, 3, 6};
    qcf2.buttons = {2};
    qcf2.maxTime = 0.40f;
    qcf2.priority = 6;
    qcf2.resultMoveId = "special_wave";
    data.motions.push_back(qcf2);
}

std::vector<FighterArchetype> buildRoster() {
    std::vector<FighterArchetype> list;

    // =========================================================
    // 1. VEX — Striker equilibre (Cyan / Or)
    // =========================================================
    {
        FighterArchetype a;
        a.id = "vex";
        a.displayName = "VEX";
        a.title = "CHRONO STRIKER";
        a.superName = "SOLAR BREAKER";
        a.statPower = 3; a.statSpeed = 4; a.statRange = 3; a.statDefense = 3;
        a.palette = {
            sf::Color(26, 36, 56),      // primary
            sf::Color(52, 211, 235),    // secondary
            sf::Color(218, 228, 240),   // armor
            sf::Color(56, 225, 255),    // glow
            sf::Color(250, 198, 62),    // scarf
            sf::Color(255, 236, 120)    // eye
        };
        auto& d = a.data;
        d.id = a.id; d.name = a.displayName; d.displayName = a.displayName;
        d.stats.maxHealth = 1000; d.stats.health = 1000;
        d.stats.maxMeter = 300;
        d.stats.walkSpeed = 6.2f; d.stats.backWalkSpeed = 4.9f;
        d.stats.dashSpeed = 13.5f; d.stats.backDashSpeed = 10.5f;
        d.stats.jumpSpeed = 15.8f; d.stats.gravity = 0.72f;
        d.stats.maxAirJumps = 1; d.stats.maxAirDashes = 1;

        d.moves["light"]        = makeStrike("light", "Jab", 5, 4, 8, 52, 5, 13, 8, 12.f, {2.f, 0.f}, 20.f, -56.f, 66.f, 26.f, MovePriority::Low, MoveProperty::Cancelable, "hit_light", "heavy", "super", 1.2f);
        d.moves["heavy"]        = makeStrike("heavy", "Cross Slash", 10, 6, 16, 108, 14, 21, 13, 24.f, {5.f, 0.f}, 22.f, -62.f, 88.f, 38.f, MovePriority::High, MoveProperty::Cancelable, "hit_heavy", "special_wave", "super", 2.8f);
        d.moves["crouch_light"] = makeStrike("crouch_light", "Low Jab", 5, 4, 9, 44, 4, 12, 8, 10.f, {1.5f, 0.f}, 18.f, -18.f, 68.f, 24.f, MovePriority::Low, MoveProperty::Low | MoveProperty::Cancelable, "hit_light", "sweep", "super");
        d.moves["sweep"]        = makeStrike("sweep", "Chrono Sweep", 11, 6, 20, 96, 12, 26, 14, 20.f, {4.5f, -7.5f}, 20.f, -6.f, 94.f, 26.f, MovePriority::Medium, MoveProperty::Low | MoveProperty::Sweep, "hit_heavy", "", "super", 2.4f);
        d.moves["overhead"]     = makeStrike("overhead", "Apex Kick", 15, 6, 14, 88, 10, 20, 11, 16.f, {3.f, 0.f}, 18.f, -74.f, 76.f, 52.f, MovePriority::Medium, MoveProperty::Overhead | MoveProperty::Cancelable, "hit_heavy", "heavy", "super", 2.2f);
        d.moves["air_light"]    = makeStrike("air_light", "Air Knee", 5, 8, 8, 56, 6, 14, 9, 10.f, {2.f, 0.f}, 16.f, -46.f, 62.f, 36.f, MovePriority::Low, MoveProperty::None, "hit_light", "air_heavy", "", 0.f, true);
        d.moves["air_heavy"]    = makeStrike("air_heavy", "Meteor Heel", 9, 9, 12, 96, 12, 20, 12, 18.f, {4.f, 2.f}, 18.f, -26.f, 78.f, 44.f, MovePriority::High, MoveProperty::Overhead, "hit_heavy", "", "", 0.f, true);

        MoveData wave;
        wave.id = "special_wave"; wave.name = "Aether Wave"; wave.displayName = "Aether Wave";
        wave.startupFrames = 12; wave.activeFrames = 6; wave.recoveryFrames = 18;
        wave.totalFrames = 36; wave.meterGain = kSpecialMeterGain;
        wave.canCancel = true; wave.canSuperCancel = true; wave.superCancelMoveId = "super";
        wave.startSound = "cast_wave";
        d.moves["special_wave"] = wave;

        MoveData dp = makeStrike("special_dp", "Rising Edge", 6, 12, 20, 128, 16, 28, 14, 24.f, {5.5f, -12.5f}, 12.f, -104.f, 68.f, 108.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::Launcher, "hit_counter", "", "super", 1.8f);
        dp.startSound = "cast_dp";
        d.moves["special_dp"] = dp;

        MoveData sup = makeStrike("super", a.superName, 14, 20, 22, 240, 48, 36, 18, 38.f, {9.f, -11.f}, 16.f, -96.f, 140.f, 110.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::GuardCrush, "hit_counter", "", "", 4.5f);
        sup.meterCost = kSuperCost; sup.meterGain = 0; sup.startSound = "super_flash";
        d.moves["super"] = sup;

        addDefaultMotions(d);
        list.push_back(a);
    }

    // =========================================================
    // 2. KAI — Rushdown Blade (Emeraude / Violet)
    // =========================================================
    {
        FighterArchetype a;
        a.id = "kai";
        a.displayName = "KAI";
        a.title = "PHANTOM BLADE";
        a.superName = "TEMPEST SEVER";
        a.statPower = 3; a.statSpeed = 5; a.statRange = 3; a.statDefense = 2;
        a.palette = {
            sf::Color(20, 38, 36),
            sf::Color(52, 235, 168),
            sf::Color(186, 240, 222),
            sf::Color(68, 255, 190),
            sf::Color(192, 96, 255),
            sf::Color(150, 255, 220)
        };
        auto& d = a.data;
        d.id = a.id; d.name = a.displayName; d.displayName = a.displayName;
        d.stats.maxHealth = 920; d.stats.health = 920;
        d.stats.maxMeter = 300;
        d.stats.walkSpeed = 7.4f; d.stats.backWalkSpeed = 5.6f;
        d.stats.dashSpeed = 16.2f; d.stats.backDashSpeed = 12.2f;
        d.stats.jumpSpeed = 17.0f; d.stats.gravity = 0.74f;
        d.stats.maxAirJumps = 1; d.stats.maxAirDashes = 2;

        d.moves["light"]        = makeStrike("light", "Quick Cut", 4, 4, 6, 46, 5, 13, 8, 9.f, {1.5f, 0.f}, 20.f, -58.f, 70.f, 26.f, MovePriority::Low, MoveProperty::Cancelable, "hit_light", "heavy", "super", 1.8f);
        d.moves["heavy"]        = makeStrike("heavy", "Twin Fang", 8, 6, 13, 98, 12, 20, 12, 18.f, {4.5f, 0.f}, 22.f, -66.f, 92.f, 44.f, MovePriority::High, MoveProperty::Cancelable, "hit_heavy", "special_wave", "super", 4.2f);
        d.moves["crouch_light"] = makeStrike("crouch_light", "Shin Nick", 4, 4, 7, 40, 4, 12, 7, 8.f, {1.2f, 0.f}, 18.f, -16.f, 70.f, 22.f, MovePriority::Low, MoveProperty::Low | MoveProperty::Cancelable, "hit_light", "sweep", "super");
        d.moves["sweep"]        = makeStrike("sweep", "Shadow Slide", 9, 7, 17, 88, 10, 26, 13, 18.f, {4.f, -8.f}, 18.f, -6.f, 98.f, 26.f, MovePriority::Medium, MoveProperty::Low | MoveProperty::Sweep, "hit_heavy", "", "super", 5.5f);
        d.moves["overhead"]     = makeStrike("overhead", "Crescent Arc", 13, 6, 12, 82, 9, 19, 11, 14.f, {2.5f, 0.f}, 18.f, -78.f, 78.f, 56.f, MovePriority::Medium, MoveProperty::Overhead | MoveProperty::Cancelable, "hit_heavy", "heavy", "super", 3.6f);
        d.moves["air_light"]    = makeStrike("air_light", "Air Flick", 4, 8, 7, 50, 5, 14, 8, 9.f, {1.5f, 0.f}, 18.f, -46.f, 68.f, 34.f, MovePriority::Low, MoveProperty::None, "hit_light", "air_heavy", "", 0.f, true);
        d.moves["air_heavy"]    = makeStrike("air_heavy", "Dive Cleave", 8, 10, 10, 92, 11, 20, 12, 16.f, {3.5f, 3.f}, 18.f, -24.f, 82.f, 44.f, MovePriority::High, MoveProperty::Overhead, "hit_heavy", "", "", 0.f, true);

        MoveData wave;
        wave.id = "special_wave"; wave.name = "Gale Shuriken"; wave.displayName = "Gale Shuriken";
        wave.startupFrames = 9; wave.activeFrames = 6; wave.recoveryFrames = 14;
        wave.totalFrames = 29; wave.meterGain = kSpecialMeterGain;
        wave.canCancel = true; wave.canSuperCancel = true; wave.superCancelMoveId = "super";
        wave.startSound = "cast_wave";
        d.moves["special_wave"] = wave;

        MoveData dp = makeStrike("special_dp", "Vortex Rise", 5, 12, 18, 116, 14, 27, 13, 20.f, {5.f, -13.5f}, 10.f, -106.f, 74.f, 112.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::Launcher, "hit_counter", "", "super", 3.5f);
        dp.startSound = "cast_dp";
        d.moves["special_dp"] = dp;

        MoveData sup = makeStrike("super", a.superName, 11, 22, 18, 228, 44, 34, 17, 32.f, {8.5f, -11.5f}, 16.f, -102.f, 155.f, 116.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::GuardCrush, "hit_counter", "", "", 7.2f);
        sup.meterCost = kSuperCost; sup.meterGain = 0; sup.startSound = "super_flash";
        d.moves["super"] = sup;

        addDefaultMotions(d);
        list.push_back(a);
    }

    // =========================================================
    // 3. ROK — Heavy Juggernaut (Ambre / Fer)
    // =========================================================
    {
        FighterArchetype a;
        a.id = "rok";
        a.displayName = "ROK";
        a.title = "IRON BASTION";
        a.superName = "TITAN CRUSH";
        a.statPower = 5; a.statSpeed = 2; a.statRange = 4; a.statDefense = 5;
        a.palette = {
            sf::Color(52, 34, 22),
            sf::Color(255, 148, 42),
            sf::Color(168, 158, 148),
            sf::Color(255, 178, 60),
            sf::Color(220, 62, 42),
            sf::Color(255, 220, 96)
        };
        auto& d = a.data;
        d.id = a.id; d.name = a.displayName; d.displayName = a.displayName;
        d.stats.maxHealth = 1220; d.stats.health = 1220;
        d.stats.defenseMultiplier = 88;
        d.stats.maxMeter = 300;
        d.stats.walkSpeed = 4.9f; d.stats.backWalkSpeed = 3.9f;
        d.stats.dashSpeed = 10.8f; d.stats.backDashSpeed = 8.4f;
        d.stats.jumpSpeed = 14.5f; d.stats.gravity = 0.78f;
        d.stats.maxAirJumps = 1; d.stats.maxAirDashes = 0;

        d.moves["light"]        = makeStrike("light", "Iron Knuckle", 7, 5, 10, 68, 8, 15, 9, 16.f, {3.f, 0.f}, 22.f, -58.f, 74.f, 32.f, MovePriority::Medium, MoveProperty::Cancelable, "hit_heavy", "heavy", "super", 1.0f);
        d.moves["heavy"]        = makeStrike("heavy", "Bunker Smash", 14, 8, 19, 145, 22, 26, 16, 32.f, {7.5f, -5.f}, 24.f, -72.f, 104.f, 52.f, MovePriority::VeryHigh, MoveProperty::Armor | MoveProperty::GuardCrush, "hit_counter", "special_wave", "super", 2.2f);
        d.moves["crouch_light"] = makeStrike("crouch_light", "Low Brace", 6, 5, 10, 56, 6, 14, 9, 14.f, {2.f, 0.f}, 20.f, -20.f, 74.f, 26.f, MovePriority::Medium, MoveProperty::Low | MoveProperty::Cancelable, "hit_light", "sweep", "super");
        d.moves["sweep"]        = makeStrike("sweep", "Seismic Reap", 13, 8, 22, 124, 18, 30, 16, 26.f, {6.f, -9.5f}, 22.f, -8.f, 106.f, 30.f, MovePriority::High, MoveProperty::Low | MoveProperty::Sweep, "hit_heavy", "", "super", 1.8f);
        d.moves["overhead"]     = makeStrike("overhead", "Anvil Drop", 17, 7, 16, 118, 18, 24, 14, 24.f, {4.5f, 0.f}, 20.f, -78.f, 88.f, 62.f, MovePriority::High, MoveProperty::Overhead | MoveProperty::Armor, "hit_heavy", "", "super", 1.5f);
        d.moves["air_light"]    = makeStrike("air_light", "Shoulder Bash", 6, 9, 9, 68, 8, 16, 10, 14.f, {2.5f, 0.f}, 18.f, -52.f, 68.f, 40.f, MovePriority::Medium, MoveProperty::None, "hit_light", "air_heavy", "", 0.f, true);
        d.moves["air_heavy"]    = makeStrike("air_heavy", "Meteor Fist", 11, 10, 14, 122, 16, 24, 14, 24.f, {5.f, 3.5f}, 18.f, -28.f, 88.f, 52.f, MovePriority::High, MoveProperty::Overhead, "hit_heavy", "", "", 0.f, true);

        MoveData wave;
        wave.id = "special_wave"; wave.name = "Magma Tremor"; wave.displayName = "Magma Tremor";
        wave.startupFrames = 14; wave.activeFrames = 6; wave.recoveryFrames = 20;
        wave.totalFrames = 40; wave.meterGain = kSpecialMeterGain;
        wave.canCancel = true; wave.canSuperCancel = true; wave.superCancelMoveId = "super";
        wave.startSound = "cast_wave";
        d.moves["special_wave"] = wave;

        MoveData dp = makeStrike("special_dp", "Volcano Fist", 8, 12, 22, 152, 22, 30, 16, 30.f, {6.5f, -14.f}, 14.f, -108.f, 78.f, 114.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::Armor | MoveProperty::Launcher, "hit_counter", "", "super", 1.4f);
        dp.startSound = "cast_dp";
        d.moves["special_dp"] = dp;

        MoveData sup = makeStrike("super", a.superName, 16, 22, 24, 290, 60, 40, 22, 46.f, {10.5f, -12.f}, 16.f, -104.f, 162.f, 120.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::GuardCrush, "hit_counter", "", "", 3.4f);
        sup.meterCost = kSuperCost; sup.meterGain = 0; sup.startSound = "super_flash";
        d.moves["super"] = sup;

        addDefaultMotions(d);
        list.push_back(a);
    }

    // =========================================================
    // 4. NYX — Zoner Mystic (Saphir / Magenta)
    // =========================================================
    {
        FighterArchetype a;
        a.id = "nyx";
        a.displayName = "NYX";
        a.title = "VOID ORACLE";
        a.superName = "ECLIPSE CANNON";
        a.statPower = 4; a.statSpeed = 3; a.statRange = 5; a.statDefense = 2;
        a.palette = {
            sf::Color(30, 20, 56),
            sf::Color(240, 88, 224),
            sf::Color(200, 198, 245),
            sf::Color(255, 108, 245),
            sf::Color(96, 178, 255),
            sf::Color(255, 195, 255)
        };
        auto& d = a.data;
        d.id = a.id; d.name = a.displayName; d.displayName = a.displayName;
        d.stats.maxHealth = 940; d.stats.health = 940;
        d.stats.maxMeter = 300;
        d.stats.walkSpeed = 6.0f; d.stats.backWalkSpeed = 5.4f;
        d.stats.dashSpeed = 14.8f; d.stats.backDashSpeed = 12.6f;
        d.stats.jumpSpeed = 16.2f; d.stats.gravity = 0.66f;
        d.stats.maxAirJumps = 2; d.stats.maxAirDashes = 1;

        d.moves["light"]        = makeStrike("light", "Void Snap", 5, 4, 8, 48, 5, 13, 8, 12.f, {2.f, 0.f}, 22.f, -58.f, 82.f, 26.f, MovePriority::Low, MoveProperty::Cancelable, "hit_light", "heavy", "super");
        d.moves["heavy"]        = makeStrike("heavy", "Rift Lance", 11, 6, 16, 102, 14, 21, 13, 24.f, {5.f, 0.f}, 26.f, -64.f, 118.f, 32.f, MovePriority::High, MoveProperty::Cancelable, "hit_heavy", "special_wave", "super", 0.8f);
        d.moves["crouch_light"] = makeStrike("crouch_light", "Low Pulse", 5, 4, 8, 42, 4, 12, 8, 10.f, {1.5f, 0.f}, 20.f, -18.f, 80.f, 22.f, MovePriority::Low, MoveProperty::Low | MoveProperty::Cancelable, "hit_light", "sweep", "super");
        d.moves["sweep"]        = makeStrike("sweep", "Astral Sweep", 11, 6, 19, 92, 12, 26, 14, 22.f, {4.5f, -7.f}, 22.f, -6.f, 112.f, 26.f, MovePriority::Medium, MoveProperty::Low | MoveProperty::Sweep, "hit_heavy", "", "super");
        d.moves["overhead"]     = makeStrike("overhead", "Star Sigil", 14, 6, 13, 86, 10, 20, 12, 16.f, {3.f, 0.f}, 20.f, -76.f, 94.f, 52.f, MovePriority::Medium, MoveProperty::Overhead | MoveProperty::Cancelable, "hit_heavy", "heavy", "super");
        d.moves["air_light"]    = makeStrike("air_light", "Orb Jab", 5, 8, 8, 52, 6, 14, 9, 10.f, {2.f, 0.f}, 18.f, -46.f, 76.f, 34.f, MovePriority::Low, MoveProperty::None, "hit_light", "air_heavy", "", 0.f, true);
        d.moves["air_heavy"]    = makeStrike("air_heavy", "Nova Scythe", 9, 9, 12, 92, 12, 20, 12, 18.f, {4.f, 2.f}, 20.f, -26.f, 96.f, 44.f, MovePriority::High, MoveProperty::Overhead, "hit_heavy", "", "", 0.f, true);

        MoveData wave;
        wave.id = "special_wave"; wave.name = "Eclipse Orb"; wave.displayName = "Eclipse Orb";
        wave.startupFrames = 10; wave.activeFrames = 6; wave.recoveryFrames = 15;
        wave.totalFrames = 31; wave.meterGain = kSpecialMeterGain;
        wave.canCancel = true; wave.canSuperCancel = true; wave.superCancelMoveId = "super";
        wave.startSound = "cast_wave";
        d.moves["special_wave"] = wave;

        MoveData dp = makeStrike("special_dp", "Void Spire", 6, 12, 18, 120, 16, 28, 14, 24.f, {5.5f, -12.f}, 16.f, -112.f, 76.f, 118.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::Launcher, "hit_counter", "", "super");
        dp.startSound = "cast_dp";
        d.moves["special_dp"] = dp;

        MoveData sup = makeStrike("super", a.superName, 14, 20, 22, 215, 44, 34, 18, 36.f, {8.f, -10.f}, 16.f, -92.f, 130.f, 102.f, MovePriority::VeryHigh, MoveProperty::Invincible | MoveProperty::GuardCrush, "hit_counter", "", "");
        sup.meterCost = kSuperCost; sup.meterGain = 0; sup.startSound = "super_flash";
        d.moves["super"] = sup;

        addDefaultMotions(d);
        list.push_back(a);
    }

    return list;
}

} // namespace

const std::vector<FighterArchetype>& Roster::getAll() {
    static const std::vector<FighterArchetype> kRoster = buildRoster();
    return kRoster;
}

const FighterArchetype& Roster::getById(const std::string& id) {
    const auto& all = getAll();
    for (const auto& a : all) {
        if (a.id == id) return a;
    }
    return all.front();
}

int Roster::indexOf(const std::string& id) {
    const auto& all = getAll();
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].id == id) return static_cast<int>(i);
    }
    return 0;
}

void Roster::attachMoveHooks(win::Fighting::FighterComponent& fighter,
                             int ownerIndex,
                             const FighterArchetype& archetype,
                             win::EventBus& eventBus) {
    // Evite le doublon audio : FightScene::setOnHitDealt gere hit_light/hit_heavy/counter/guard/crush
    for (const auto& kv : archetype.data.moves) {
        if (auto* mv = fighter.getMove(kv.first)) {
            mv->hitSound.clear();
            mv->blockSound.clear();
            for (auto& hb : mv->hitboxes) hb.hitSound.clear();
        }
    }

    if (auto* wave = fighter.getMove("special_wave")) {
        const std::string id = archetype.id;
        const sf::Color color = archetype.palette.glow;
        wave->setOnStart([&fighter, &eventBus, ownerIndex, id, color](win::Entity& self) {
            const float dir = (fighter.getFacing() == "right") ? 1.f : -1.f;
            ProjectileSpawnRequest req;
            req.ownerIndex = ownerIndex;
            req.position = {self.getPosition().x + dir * 56.f, self.getPosition().y - 36.f};
            req.color = color;
            if (id == "nyx") {
                req.velocity = {dir * 980.f, 0.f};
                req.radius = 28.f;
                req.damage = 78;
                req.chipDamage = 15;
                eventBus.publish(req);
                // Deuxieme orbe decalee plus haute
                ProjectileSpawnRequest req2 = req;
                req2.position.y -= 34.f;
                req2.velocity = {dir * 740.f, -25.f};
                req2.radius = 18.f;
                req2.damage = 42;
                req2.chipDamage = 8;
                eventBus.publish(req2);
            } else if (id == "kai") {
                req.velocity = {dir * 1120.f, 0.f};
                req.radius = 20.f;
                req.damage = 64;
                req.chipDamage = 12;
                eventBus.publish(req);
            } else if (id == "rok") {
                req.position.y = kGroundEntityY + 2.f;
                req.velocity = {dir * 690.f, 0.f};
                req.radius = 34.f;
                req.damage = 96;
                req.chipDamage = 20;
                req.pushback = 36.f;
                req.guardCrush = false;
                eventBus.publish(req);
            } else {
                req.velocity = {dir * 880.f, 0.f};
                req.radius = 24.f;
                req.damage = 72;
                req.chipDamage = 14;
                eventBus.publish(req);
            }
        });
    }

    if (auto* dp = fighter.getMove("special_dp")) {
        dp->setOnStart([&fighter](win::Entity& self) {
            fighter.setInvincible(14);
            if (!fighter.isAirborne()) {
                const float dir = (fighter.getFacing() == "right") ? 1.f : -1.f;
                self.setVelocity({dir * 240.f, -540.f});
            }
        });
    }

    if (auto* heavy = fighter.getMove("heavy")) {
        if (archetype.id == "rok") {
            heavy->setOnStart([&fighter](win::Entity&) {
                fighter.setArmor(16);
            });
        }
    }

    if (auto* sup = fighter.getMove("super")) {
        const std::string title = archetype.superName;
        const sf::Color color = archetype.palette.glow;
        const bool spawnsBeam = (archetype.id == "nyx" || archetype.id == "vex");
        sup->setOnStart([&fighter, &eventBus, ownerIndex, title, color, spawnsBeam](win::Entity& self) {
            fighter.setInvincible(26);
            fighter.setSuperFreeze(22);
            SuperFlashRequest flash;
            flash.ownerIndex = ownerIndex;
            flash.position = {self.getPosition().x, self.getPosition().y - 45.f};
            flash.color = color;
            flash.moveTitle = title;
            eventBus.publish(flash);

            if (spawnsBeam) {
                const float dir = (fighter.getFacing() == "right") ? 1.f : -1.f;
                ProjectileSpawnRequest req;
                req.ownerIndex = ownerIndex;
                req.position = {self.getPosition().x + dir * 70.f, self.getPosition().y - 40.f};
                req.velocity = {dir * 1340.f, 0.f};
                req.radius = 44.f;
                req.damage = 145;
                req.chipDamage = 32;
                req.stun = 32;
                req.blockStun = 18;
                req.pushback = 44.f;
                req.meterGain = 0;
                req.color = color;
                req.isSuper = true;
                req.guardCrush = true;
                req.life = 2.0f;
                eventBus.publish(req);
            }
        });
    }
}

} // namespace kronos
