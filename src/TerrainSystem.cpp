#include "TerrainSystem.h"

#include <algorithm>
#include <cmath>

namespace dino {

namespace {
constexpr float MIN_GROUND_Y = -360.0f;
constexpr float MAX_GROUND_Y = 320.0f;
constexpr float PIT_FLOOR_Y = 960.0f;
constexpr float PI = 3.14159265358979323846f;

QColor lerpColor(const QColor& a, const QColor& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return QColor(
        static_cast<int>(a.red() + (b.red() - a.red()) * t),
        static_cast<int>(a.green() + (b.green() - a.green()) * t),
        static_cast<int>(a.blue() + (b.blue() - a.blue()) * t),
        static_cast<int>(a.alpha() + (b.alpha() - a.alpha()) * t)
    );
}

BiomePalette makeJunglePalette() {
    return {
        QColor(46, 134, 171),   // skyTop
        QColor(168, 224, 214),  // skyBottom
        QColor(54, 108, 114),   // farMountain
        QColor(35, 82, 74),     // midMountain
        QColor(68, 178, 76),    // groundTop
        QColor(92, 62, 42),     // groundFill
        QColor(56, 37, 25),     // groundDeep
        QColor(42, 136, 56),    // decorPrimary
        QColor(118, 212, 92),   // decorSecondary
        BiomeKind::Jungle,
        0.22f
    };
}

BiomePalette makeCanyonPalette() {
    return {
        QColor(156, 78, 52),    // skyTop
        QColor(246, 184, 110),  // skyBottom
        QColor(148, 76, 58),    // farMountain
        QColor(112, 52, 42),    // midMountain
        QColor(214, 132, 68),   // groundTop
        QColor(148, 78, 46),    // groundFill
        QColor(92, 45, 28),     // groundDeep
        QColor(118, 146, 62),   // decorPrimary (desert scrub/cacti)
        QColor(232, 186, 128),  // decorSecondary (bones/sandstone)
        BiomeKind::Canyon,
        0.45f
    };
}

BiomePalette makeVolcanicPalette() {
    return {
        QColor(34, 20, 38),     // skyTop
        QColor(148, 48, 42),    // skyBottom
        QColor(64, 30, 40),     // farMountain
        QColor(46, 22, 28),     // midMountain
        QColor(92, 74, 82),     // groundTop
        QColor(52, 40, 48),     // groundFill
        QColor(30, 22, 28),     // groundDeep
        QColor(242, 102, 34),   // decorPrimary (lava vents/embers)
        QColor(142, 118, 126),  // decorSecondary (basalt shards)
        BiomeKind::Volcanic,
        0.85f
    };
}

BiomePalette blendPalettes(const BiomePalette& a, const BiomePalette& b, float t) {
    BiomePalette out;
    out.skyTop = lerpColor(a.skyTop, b.skyTop, t);
    out.skyBottom = lerpColor(a.skyBottom, b.skyBottom, t);
    out.farMountain = lerpColor(a.farMountain, b.farMountain, t);
    out.midMountain = lerpColor(a.midMountain, b.midMountain, t);
    out.groundTop = lerpColor(a.groundTop, b.groundTop, t);
    out.groundFill = lerpColor(a.groundFill, b.groundFill, t);
    out.groundDeep = lerpColor(a.groundDeep, b.groundDeep, t);
    out.decorPrimary = lerpColor(a.decorPrimary, b.decorPrimary, t);
    out.decorSecondary = lerpColor(a.decorSecondary, b.decorSecondary, t);
    out.primaryKind = (t < 0.5f) ? a.primaryKind : b.primaryKind;
    out.meteorIntensity = a.meteorIntensity + (b.meteorIntensity - a.meteorIntensity) * t;
    return out;
}
} // namespace

TerrainSystem::TerrainSystem() {
    reset();
}

void TerrainSystem::reset(uint32_t seed) {
    m_rng.seed(seed);
    m_samples.clear();
    m_pendingSpawns.clear();
    m_startIndex = -40;
    m_cursorY = 206.0f;
    m_chunksGenerated = 0;

    // Initial safe runway from x = -320 to x = +440
    const int safeSamples = 95;
    for (int i = 0; i < safeSamples; ++i) {
        float x = static_cast<float>(m_startIndex + i) * TERRAIN_STEP;
        float gentle = std::sin(x * 0.012f) * 3.0f;
        m_cursorY = 206.0f + gentle;
        uint8_t decor = (i % 9 == 0) ? 1 : ((i % 4 == 0) ? 2 : 0);
        appendSample(m_cursorY, false, false, false, decor);

        if (i == 66) {
            m_pendingSpawns.push_back({x, m_cursorY, SegmentEventKind::SpawnEgg});
        } else if (i == 82) {
            m_pendingSpawns.push_back({x, m_cursorY, SegmentEventKind::SpawnCritter});
        }
    }
}

void TerrainSystem::ensureGeneratedUpTo(float maxWorldX) {
    while (endWorldX() < maxWorldX) {
        generateNextChunk();
    }
}

void TerrainSystem::pruneBefore(float minWorldX) {
    int targetStartIdx = static_cast<int>(std::floor(minWorldX / TERRAIN_STEP));
    while (!m_samples.empty() && m_startIndex < targetStartIdx && m_samples.size() > 64) {
        m_samples.pop_front();
        ++m_startIndex;
    }
}

TerrainQuery TerrainSystem::queryAt(float worldX) const {
    TerrainQuery q;
    if (m_samples.empty()) {
        return q;
    }

    float exactIdx = (worldX / TERRAIN_STEP) - static_cast<float>(m_startIndex);
    int maxIdx = static_cast<int>(m_samples.size()) - 1;
    if (exactIdx <= 0.0f) {
        const auto& f = m_samples.front();
        q.y = f.y;
        q.hasTar = f.hasTar;
        q.hasLava = f.hasLava;
        q.isPit = f.isPit;
        q.hasCave = !f.caves.empty();
        q.surfaceSolid = f.surfaceSolid;
        q.caves = f.caves;
        return q;
    }
    if (exactIdx >= static_cast<float>(maxIdx)) {
        const auto& b = m_samples.back();
        q.y = b.y;
        q.hasTar = b.hasTar;
        q.hasLava = b.hasLava;
        q.isPit = b.isPit;
        q.hasCave = !b.caves.empty();
        q.surfaceSolid = b.surfaceSolid;
        q.caves = b.caves;
        return q;
    }

    int idx0 = static_cast<int>(std::floor(exactIdx));
    int idx1 = std::min(idx0 + 1, maxIdx);
    float frac = exactIdx - static_cast<float>(idx0);

    const TerrainSample& s0 = m_samples[idx0];
    const TerrainSample& s1 = m_samples[idx1];

    q.isPit = s0.isPit && s1.isPit;
    q.hasTar = s0.hasTar || s1.hasTar;
    q.hasLava = s0.hasLava || s1.hasLava;

    if (s0.isPit != s1.isPit) {
        q.y = (frac < 0.5f) ? s0.y : s1.y;
        q.slope = 0.0f;
    } else {
        q.y = s0.y + (s1.y - s0.y) * frac;
        q.slope = (s1.y - s0.y) / TERRAIN_STEP;
    }

    q.surfaceSolid = (frac < 0.5f) ? s0.surfaceSolid : s1.surfaceSolid;

    // Interpolate matching CaveLayer branchIds cleanly
    for (const auto& c0 : s0.caves) {
        const CaveLayer* match = nullptr;
        for (const auto& c1 : s1.caves) {
            if (c1.branchId == c0.branchId) {
                match = &c1;
                break;
            }
        }
        if (match) {
            CaveLayer out;
            out.branchId = c0.branchId;
            out.parentBranchId = (c0.parentBranchId != 0) ? c0.parentBranchId : match->parentBranchId;
            out.ceilingY = c0.ceilingY + (match->ceilingY - c0.ceilingY) * frac;
            out.floorY = c0.floorY + (match->floorY - c0.floorY) * frac;
            out.floorSlope = (match->floorY - c0.floorY) / TERRAIN_STEP;
            out.hasLava = c0.hasLava || match->hasLava;
            out.openTop = (frac < 0.5f) ? c0.openTop : match->openTop;
            q.caves.push_back(out);
        } else if (frac < 0.5f) {
            q.caves.push_back(c0);
        }
    }
    for (const auto& c1 : s1.caves) {
        bool seen = false;
        for (const auto& c0 : s0.caves) {
            if (c0.branchId == c1.branchId) {
                seen = true;
                break;
            }
        }
        if (!seen && frac >= 0.5f) {
            q.caves.push_back(c1);
        }
    }

    std::sort(q.caves.begin(), q.caves.end(), [](const CaveLayer& a, const CaveLayer& b) {
        return a.floorY < b.floorY;
    });
    q.hasCave = !q.caves.empty();
    return q;
}

std::vector<TerrainSpawnHint> TerrainSystem::consumeSpawnHints() {
    std::vector<TerrainSpawnHint> out;
    out.swap(m_pendingSpawns);
    return out;
}

BiomePalette TerrainSystem::paletteAtDistance(float meters) {
    static const BiomePalette jungle = makeJunglePalette();
    static const BiomePalette canyon = makeCanyonPalette();
    static const BiomePalette volcanic = makeVolcanicPalette();

    // Faster, punchier biome transitions (~160m per biome)
    float cyclePos = std::fmod(std::max(0.0f, meters), 480.0f);
    constexpr float trans = 25.0f;

    if (cyclePos < 135.0f) {
        return jungle;
    }
    if (cyclePos < 135.0f + trans) {
        return blendPalettes(jungle, canyon, (cyclePos - 135.0f) / trans);
    }
    if (cyclePos < 295.0f) {
        return canyon;
    }
    if (cyclePos < 295.0f + trans) {
        return blendPalettes(canyon, volcanic, (cyclePos - 295.0f) / trans);
    }
    if (cyclePos < 455.0f) {
        return volcanic;
    }
    return blendPalettes(volcanic, jungle, (cyclePos - 455.0f) / trans);
}

const char* TerrainSystem::biomeNameAtDistance(float meters) {
    BiomePalette p = paletteAtDistance(meters);
    switch (p.primaryKind) {
    case BiomeKind::Jungle:
        return "PRIMEVAL JUNGLE";
    case BiomeKind::Canyon:
        return "RED CANYON";
    case BiomeKind::Volcanic:
        return "VOLCANIC WASTES";
    }
    return "PREHISTORIC WILDS";
}

void TerrainSystem::appendSample(float y, bool hasTar, bool hasLava, bool isPit, uint8_t decor) {
    TerrainSample s;
    s.y = y;
    s.hasTar = hasTar;
    s.hasLava = hasLava;
    s.isPit = isPit;
    s.decorType = decor;
    m_samples.push_back(s);
}

float TerrainSystem::randFloat(float lo, float hi) {
    std::uniform_real_distribution<float> dist(lo, hi);
    return dist(m_rng);
}

int TerrainSystem::randInt(int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(m_rng);
}

void TerrainSystem::generateNextChunk() {
    ++m_chunksGenerated;
    float currentEndX = endWorldX() + TERRAIN_STEP;
    float distMeters = std::max(0.0f, currentEndX / PIXELS_PER_METER);
    float difficulty = std::clamp(distMeters / 650.0f, 0.0f, 1.0f);
    BiomeKind biome = paletteAtDistance(distMeters).primaryKind;

    ChunkPattern pattern = ChunkPattern::GentleRoll;
    int roll = randInt(0, 99);

    if (distMeters < 115.0f) {
        // Gentle ~10-second opening warm-up: rolling hills & flat plains with light obstacles
        pattern = (m_chunksGenerated % 2 == 1) ? ChunkPattern::GentleRoll : ChunkPattern::FlatLands;
    } else if (m_cursorY < -280.0f) {
        // High up on a towering mountain peak: launch off a dramatic cliff drop or steep downhill!
        pattern = (roll < 58) ? ChunkPattern::CliffDrop : ChunkPattern::DownhillRush;
    } else if (m_cursorY > 275.0f) {
        // Deep down in a valley: climb back up a towering mountain!
        pattern = (roll < 75) ? ChunkPattern::MountainClimb : ChunkPattern::UphillClimb;
    } else if (m_chunksGenerated >= 1 && m_cursorY >= -280.0f && m_cursorY < 260.0f && roll < 24) {
        // Branching caves generate across every biome & mountain/valley terrain!
        pattern = ChunkPattern::CaveSystem;
    } else if (biome == BiomeKind::Jungle) {
        if (roll < 42) pattern = ChunkPattern::MountainClimb;
        else if (roll < 56) pattern = ChunkPattern::FlatLands;
        else if (roll < 68) pattern = ChunkPattern::CliffDrop;
        else if (roll < 78) pattern = ChunkPattern::DownhillRush;
        else if (roll < 86) pattern = ChunkPattern::TarFlat;
        else if (roll < 93) pattern = ChunkPattern::PlateauRidge;
        else pattern = ChunkPattern::AbyssPit;
    } else if (biome == BiomeKind::Canyon) {
        if (roll < 44) pattern = ChunkPattern::MountainClimb;
        else if (roll < 62) pattern = ChunkPattern::CliffDrop;
        else if (roll < 74) pattern = ChunkPattern::FlatLands;
        else if (roll < 85) pattern = ChunkPattern::PlateauRidge;
        else if (roll < 93) pattern = ChunkPattern::AbyssPit;
        else pattern = ChunkPattern::DownhillRush;
    } else {
        // Volcanic Wastes: towering volcanic peaks, cliffs, lava pools, craters & occasional flats!
        if (roll < 42) pattern = ChunkPattern::MountainClimb;
        else if (roll < 58) pattern = ChunkPattern::LavaPool;
        else if (roll < 72) pattern = ChunkPattern::CliffDrop;
        else if (roll < 82) pattern = ChunkPattern::FlatLands;
        else if (roll < 91) pattern = ChunkPattern::CraterDip;
        else pattern = ChunkPattern::AbyssPit;
    }

    const float startY = m_cursorY;

    switch (pattern) {
    case ChunkPattern::GentleRoll: {
        int count = randInt(20, 32);
        float targetY = std::clamp(startY + randFloat(-28.0f, 28.0f), MIN_GROUND_Y + 30.0f, MAX_GROUND_Y - 25.0f);
        float waveAmp = randFloat(6.0f, 14.0f);
        for (int i = 0; i < count; ++i) {
            float t = static_cast<float>(i + 1) / static_cast<float>(count);
            float ease = 0.5f - 0.5f * std::cos(t * PI);
            float y = std::clamp(startY + (targetY - startY) * ease + std::sin(t * PI * 2.0f) * waveAmp, MIN_GROUND_Y, MAX_GROUND_Y);
            uint8_t decor = (randInt(0, 7) == 0) ? 1 : ((randInt(0, 3) == 0) ? 2 : 0);
            appendSample(y, false, false, false, decor);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (distMeters < 115.0f) {
                if (i == count / 2) {
                    m_pendingSpawns.push_back({wx, y, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnEgg : SegmentEventKind::SpawnBoulder});
                }
            } else if (i == count / 3) {
                int r = randInt(0, 99);
                if (r < 34) m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnEgg});
                else if (r < 60) m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnCritter});
                else m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnPterosaur});
            } else if (i == (2 * count) / 3 && randInt(0, 99) < 48 + static_cast<int>(difficulty * 25)) {
                int r2 = randInt(0, 99);
                m_pendingSpawns.push_back({wx, y, (r2 < 35) ? SegmentEventKind::SpawnPredatorDino : SegmentEventKind::SpawnBoulder});
            }
        }
        break;
    }

    case ChunkPattern::DownhillRush: {
        int count = randInt(24, 36);
        float drop = randFloat(75.0f, 145.0f);
        float targetY = std::clamp(startY + drop, MIN_GROUND_Y + 40.0f, MAX_GROUND_Y);
        for (int i = 0; i < count; ++i) {
            float t = static_cast<float>(i + 1) / static_cast<float>(count);
            float ease = 0.5f - 0.5f * std::cos(t * PI);
            float y = startY + (targetY - startY) * ease;
            appendSample(y, false, false, false, (i % 6 == 0) ? 2 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == count / 2) {
                m_pendingSpawns.push_back({wx, y - 16.0f, SegmentEventKind::SpawnEgg});
            } else if (i == count - 5 && randInt(0, 99) < 60) {
                m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnCritter});
            }
        }
        break;
    }

    case ChunkPattern::UphillClimb: {
        int count = randInt(22, 32);
        float climb = randFloat(65.0f, 120.0f);
        float targetY = std::clamp(startY - climb, MIN_GROUND_Y, MAX_GROUND_Y - 25.0f);
        for (int i = 0; i < count; ++i) {
            float t = static_cast<float>(i + 1) / static_cast<float>(count);
            float ease = 0.5f - 0.5f * std::cos(t * PI);
            float y = startY + (targetY - startY) * ease;
            appendSample(y, false, false, false, (i % 5 == 0) ? 1 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == count / 2) {
                m_pendingSpawns.push_back({wx, y - 16.0f, SegmentEventKind::SpawnEgg});
            }
        }
        break;
    }

    case ChunkPattern::MountainClimb: {
        // Towering mountain ascent + high ridge peak!
        int climbCount = randInt(30, 44);
        int ridgeCount = randInt(12, 18);
        float climb = randFloat(185.0f, 320.0f);
        float peakY = std::clamp(startY - climb, MIN_GROUND_Y, MAX_GROUND_Y - 120.0f);

        for (int i = 0; i < climbCount; ++i) {
            float t = static_cast<float>(i + 1) / static_cast<float>(climbCount);
            float ease = 0.5f - 0.5f * std::cos(t * PI);
            float y = startY + (peakY - startY) * ease + std::sin(t * PI * 3.0f) * 4.0f;
            y = std::clamp(y, MIN_GROUND_Y, MAX_GROUND_Y);
            appendSample(y, false, false, false, (i % 6 == 0) ? 1 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == climbCount / 2) {
                m_pendingSpawns.push_back({wx, y - 16.0f, SegmentEventKind::SpawnEgg});
            }
        }
        for (int j = 0; j < ridgeCount; ++j) {
            float y = peakY + std::sin(static_cast<float>(j) * 0.4f) * 2.5f;
            appendSample(y, false, false, false, (j % 4 == 0) ? 2 : 0);
            m_cursorY = y;
            float wx = currentEndX + static_cast<float>(climbCount + j) * TERRAIN_STEP;
            if (j == ridgeCount / 3) {
                m_pendingSpawns.push_back({wx, y, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnPredatorDino : SegmentEventKind::SpawnTriceratops});
            } else if (j == (2 * ridgeCount) / 3) {
                m_pendingSpawns.push_back({wx, y, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnBoulder : SegmentEventKind::SpawnEgg});
            }
        }
        break;
    }

    case ChunkPattern::CliffDrop: {
        // Launchable cliff edge dropping sharply into a lower valley!
        int lead = 8;
        int valley = randInt(18, 28);
        float drop = randFloat(100.0f, 185.0f);
        float lowerY = std::clamp(startY + drop, MIN_GROUND_Y + 90.0f, MAX_GROUND_Y);

        for (int i = 0; i < lead; ++i) {
            float y = startY - static_cast<float>(i) * 0.6f; // slight upward ski-jump lip!
            appendSample(y, false, false, false, (i == lead - 2) ? 2 : 0);
            m_cursorY = y;
        }
        // 3-sample near-vertical cliff face
        for (int c = 1; c <= 3; ++c) {
            float t = static_cast<float>(c) / 3.0f;
            float y = startY + (lowerY - startY) * t;
            appendSample(y, false, false, false, 0);
            m_cursorY = y;
            if (c == 2) {
                float wx = currentEndX + static_cast<float>(lead + c) * TERRAIN_STEP;
                m_pendingSpawns.push_back({wx, startY - 22.0f, SegmentEventKind::SpawnEgg});
            }
        }
        for (int j = 0; j < valley; ++j) {
            float y = lowerY + std::sin(static_cast<float>(j) * 0.35f) * 3.0f;
            appendSample(y, false, false, false, (j % 5 == 0) ? 1 : 0);
            m_cursorY = y;
            float wx = currentEndX + static_cast<float>(lead + 3 + j) * TERRAIN_STEP;
            if (j == valley / 3) {
                m_pendingSpawns.push_back({wx, y, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnTriceratops : SegmentEventKind::SpawnPredatorDino});
            } else if (j == (2 * valley) / 3) {
                m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnBoulder});
            }
        }
        break;
    }

    case ChunkPattern::PlateauRidge: {
        int count = randInt(26, 38);
        float ridgeLift = randFloat(22.0f, 38.0f);
        float plateauY = std::clamp(startY - ridgeLift, MIN_GROUND_Y, MAX_GROUND_Y - 30.0f);
        for (int i = 0; i < count; ++i) {
            float y = startY;
            if (i < 6) {
                float t = static_cast<float>(i + 1) / 6.0f;
                y = startY + (plateauY - startY) * t;
            } else if (i < count - 6) {
                y = plateauY + std::sin(static_cast<float>(i) * 0.3f) * 1.5f;
            } else {
                float t = static_cast<float>(i - (count - 6) + 1) / 6.0f;
                y = plateauY + (startY - plateauY) * t;
            }
            uint8_t decor = (i > 6 && i < count - 6 && i % 5 == 0) ? 1 : 0;
            appendSample(y, false, false, false, decor);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == count / 2) {
                m_pendingSpawns.push_back({wx, y, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnTriceratops : SegmentEventKind::SpawnEgg});
            }
        }
        break;
    }

    case ChunkPattern::TarFlat: {
        int lead = 8;
        int tarLen = randInt(7, 12);
        int tail = 10;
        int total = lead + tarLen + tail;
        float flatY = std::clamp(startY, MIN_GROUND_Y + 25.0f, MAX_GROUND_Y - 15.0f);
        for (int i = 0; i < total; ++i) {
            bool isTar = (i >= lead && i < lead + tarLen);
            float y = flatY + (isTar ? 2.0f : 0.0f);
            appendSample(y, isTar, false, false, (!isTar && i % 4 == 0) ? 2 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == lead + tarLen / 2 && randInt(0, 99) < 75) {
                m_pendingSpawns.push_back({wx, flatY - 26.0f, SegmentEventKind::SpawnEgg});
            }
        }
        m_cursorY = flatY;
        break;
    }

    case ChunkPattern::LavaPool: {
        int lead = 9;
        int lavaLen = randInt(6, 10 + static_cast<int>(difficulty * 3));
        int tail = 11;
        int total = lead + lavaLen + tail;
        float flatY = std::clamp(startY, MIN_GROUND_Y + 30.0f, MAX_GROUND_Y - 15.0f);
        for (int i = 0; i < total; ++i) {
            bool isLava = (i >= lead && i < lead + lavaLen);
            float y = flatY + (isLava ? 3.0f : 0.0f);
            appendSample(y, false, isLava, false, (!isLava && i % 4 == 0) ? 1 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == lead + lavaLen / 2) {
                m_pendingSpawns.push_back({wx, flatY - 28.0f, SegmentEventKind::SpawnEgg});
            }
        }
        m_cursorY = flatY;
        break;
    }

    case ChunkPattern::AbyssPit: {
        int lead = 8;
        int pitLen = randInt(6, 9 + static_cast<int>(difficulty * 2));
        int tail = 12;
        int total = lead + pitLen + tail;
        float rimY = std::clamp(startY, MIN_GROUND_Y + 25.0f, MAX_GROUND_Y - 25.0f);
        float landingY = std::clamp(rimY + randFloat(4.0f, 18.0f), MIN_GROUND_Y + 25.0f, MAX_GROUND_Y - 12.0f);
        for (int i = 0; i < total; ++i) {
            if (i < lead) {
                appendSample(rimY, false, false, false, (i == lead - 2) ? 2 : 0);
                m_cursorY = rimY;
            } else if (i < lead + pitLen) {
                appendSample(PIT_FLOOR_Y, false, false, true, 0);
                if (i == lead + pitLen / 2 && randInt(0, 99) < 80) {
                    float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
                    m_pendingSpawns.push_back({wx, rimY - 30.0f, SegmentEventKind::SpawnEgg});
                }
            } else {
                appendSample(landingY, false, false, false, (i == lead + pitLen + 2) ? 1 : 0);
                m_cursorY = landingY;
            }
        }
        break;
    }

    case ChunkPattern::CraterDip: {
        int count = randInt(22, 30);
        float rimY = std::clamp(startY, MIN_GROUND_Y + 20.0f, MAX_GROUND_Y - 40.0f);
        float depth = randFloat(26.0f, 42.0f);
        for (int i = 0; i < count; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(count - 1);
            float dip = std::sin(t * PI) * depth;
            float y = std::clamp(rimY + dip, MIN_GROUND_Y, MAX_GROUND_Y);
            bool centerLava = (biome == BiomeKind::Volcanic) && (i >= count / 2 - 2 && i <= count / 2 + 2);
            appendSample(y, false, centerLava, false, (i == 0 || i == count - 1) ? 2 : 0);
            m_cursorY = y;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == count / 2 && !centerLava && randInt(0, 99) < 60) {
                m_pendingSpawns.push_back({wx, y, SegmentEventKind::SpawnCritter});
            }
        }
        m_cursorY = rimY;
        break;
    }

    case ChunkPattern::FlatLands: {
        // Open flat plains for high-speed sprinting & lively dinosaur/obstacle encounters
        int count = randInt(34, 50);
        float flatY = std::clamp(startY, MIN_GROUND_Y + 60.0f, MAX_GROUND_Y - 25.0f);
        for (int i = 0; i < count; ++i) {
            appendSample(flatY, false, false, false, (i % 7 == 0) ? 1 : ((i % 4 == 0) ? 2 : 0));
            m_cursorY = flatY;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (distMeters < 115.0f) {
                if (i == count / 2) {
                    m_pendingSpawns.push_back({wx, flatY, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnCritter : SegmentEventKind::SpawnBoulder});
                }
            } else if (i == count / 4) {
                m_pendingSpawns.push_back({wx, flatY, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnPredatorDino : SegmentEventKind::SpawnTriceratops});
            } else if (i == count / 2) {
                m_pendingSpawns.push_back({wx, flatY, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnBoulder : SegmentEventKind::SpawnPterosaur});
            } else if (i == (3 * count) / 4) {
                m_pendingSpawns.push_back({wx, flatY, (randInt(0, 99) < 60) ? SegmentEventKind::SpawnPredatorDino : SegmentEventKind::SpawnEgg});
            }
        }
        break;
    }

    case ChunkPattern::CaveSystem:
        generateCaveChunk();
        break;
    }
}

void TerrainSystem::generateCaveChunk() {
    float currentEndX = endWorldX() + TERRAIN_STEP;
    float distMeters = std::max(0.0f, currentEndX / PIXELS_PER_METER);
    BiomeKind biome = paletteAtDistance(distMeters).primaryKind;

    float startY = std::clamp(m_cursorY, MIN_GROUND_Y + 25.0f, 235.0f);
    float endSurfaceY = std::clamp(startY + randFloat(-26.0f, 26.0f), MIN_GROUND_Y + 25.0f, 240.0f);

    // Branch timeline lengths (samples, 1 sample = 8px)
    int openLen = randInt(12, 17);      // 96..136px entrance chute
    int trunkLen = randInt(14, 20);     // 112..160px initial tunnel before Fork 1
    int fork1X = openLen + trunkLen;

    bool splitA = (randInt(0, 99) < 75);
    bool mergeA = splitA && (randInt(0, 99) < 55);
    bool splitB = (randInt(0, 99) < 85);
    bool mergeB = splitB && (randInt(0, 99) < 55);

    auto pickExitLen = [&](bool deepBranch) -> int {
        int style = randInt(0, 2);
        if (style == 0) return deepBranch ? randInt(34, 48) : randInt(24, 34); // long gentle slope
        if (style == 1) return deepBranch ? randInt(30, 42) : randInt(20, 30); // terraced slope
        return deepBranch ? randInt(18, 25) : randInt(11, 17);                 // steeper chute
    };

    // Upper Branch A (and optional A1/A2 sub-branches, optionally merging back into 1 exit!)
    int aRunLen = randInt(16, 22);
    int forkAX = fork1X + aRunLen;
    int a1Run = randInt(12, 18);
    int exitA1Len = pickExitLen(false);
    int exitA1End = forkAX + a1Run + exitA1Len;

    int mergeAX = forkAX + randInt(16, 22);
    int mergeAEnd = mergeAX + randInt(10, 14);
    int mergedAExitLen = pickExitLen(false);

    int a2Run = splitA ? randInt(24, 34) : randInt(14, 20);
    int exitA2Len = pickExitLen(false);
    int a2ExitStart = mergeA ? (mergeAEnd + randInt(6, 12))
                             : (splitA ? (exitA1End + randInt(6, 12)) : (fork1X + a2Run));
    int exitA2End = a2ExitStart + (mergeA ? mergedAExitLen : exitA2Len);

    // Lower Branch B (deep underground, optionally subdividing into B1/B2 and optionally merging!)
    int bRunLen = randInt(20, 26);
    int forkBX = fork1X + bRunLen;
    int b1Start = forkBX;
    int b1ExitStart = std::max(exitA2End + randInt(6, 12), forkBX + randInt(22, 30));
    int exitB1Len = pickExitLen(true);
    int exitB1End = b1ExitStart + exitB1Len;

    int mergeBX = std::max(exitA2End + randInt(6, 10), forkBX + randInt(24, 34));
    int mergeBEnd = mergeBX + randInt(14, 18);
    int mergedBExitLen = pickExitLen(true);

    int b2ExitStart = mergeB ? (mergeBEnd + randInt(8, 14))
                             : (splitB ? (exitB1End + randInt(10, 16))
                                       : std::max(exitA2End + randInt(10, 16), fork1X + randInt(34, 46)));
    int exitB2Len = pickExitLen(true);
    int exitB2End = b2ExitStart + (mergeB ? mergedBExitLen : exitB2Len);

    int totalLen = exitB2End;
    std::vector<TerrainSample> buf(totalLen);

    // 1. Pre-fill surface terrain across the entire cave network
    for (int i = 0; i < totalLen; ++i) {
        float t = static_cast<float>(i + 1) / static_cast<float>(totalLen);
        buf[i].y = startY + (endSurfaceY - startY) * t + std::sin(t * PI * 3.0f) * 8.0f;
        buf[i].surfaceSolid = true;
        buf[i].decorType = (i % 8 == 0) ? 1 : ((i % 4 == 0) ? 2 : 0);
    }

    auto clearSurfaceOpening = [&](int s, int e) {
        for (int i = std::max(0, s); i < std::min(totalLen, e); ++i) {
            buf[i].surfaceSolid = false;
            buf[i].decorType = 0;
        }
    };
    clearSurfaceOpening(0, openLen);

    auto addLayer = [&](int i, int branchId, float ceilY, float floorY, bool openTop, bool lava, int parentId = 0) {
        if (i < 0 || i >= totalLen) return;
        CaveLayer cl;
        cl.branchId = branchId;
        cl.parentBranchId = parentId;
        cl.ceilingY = ceilY;
        cl.floorY = floorY;
        cl.openTop = openTop;
        cl.hasLava = lava;
        buf[i].caves.push_back(cl);
    };

    // Emits a varied exit ramp whose ceiling tapers smoothly all the way up to surfaceY + 6px
    // before opening to the sky, eliminating vertical cliff walls at cave exits!
    auto emitExitRamp = [&](int startIdx, int len, float fromFloorY, int branchId, float clearance) {
        int style = randInt(0, 2);
        float startCeilY = std::max(buf[startIdx].y + 14.0f, fromFloorY - clearance);

        for (int k = 0; k < len; ++k) {
            int idx = startIdx + k;
            float t = static_cast<float>(k + 1) / static_cast<float>(len);
            float ease = 0.0f;
            if (style == 0) {
                ease = 0.65f * t + 0.35f * (0.5f - 0.5f * std::cos(t * PI));
            } else if (style == 1) {
                ease = t - 0.09f * std::sin(t * PI * 2.0f);
            } else {
                ease = 0.5f - 0.5f * std::cos(t * PI);
            }
            float floorY = fromFloorY + (buf[idx].y - fromFloorY) * ease;
            // Ceiling tapers up to surface + 6px by t = 0.68, then opens to sky!
            float ceilT = std::min(1.0f, t / 0.68f);
            float ceilEase = 0.5f - 0.5f * std::cos(ceilT * PI);
            float ceilY = startCeilY + ((buf[idx].y + 6.0f) - startCeilY) * ceilEase;
            ceilY = std::min(ceilY, floorY - 36.0f);

            bool isOpen = (floorY <= buf[idx].y + 42.0f) || (ceilT >= 0.98f);
            if (isOpen) {
                buf[idx].surfaceSolid = false;
                buf[idx].decorType = 0;
                ceilY = buf[idx].y - 45.0f;
            }
            addLayer(idx, branchId, ceilY, floorY, isOpen, false, 0);

            if (len >= 24 && k == len / 3 && !isOpen && floorY - ceilY >= 44.0f) {
                float wx = currentEndX + static_cast<float>(idx) * TERRAIN_STEP;
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, branchId});
            } else if (len >= 28 && k == (2 * len) / 3) {
                float wx = currentEndX + static_cast<float>(idx) * TERRAIN_STEP;
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnCritter, true, branchId});
            }
        }
    };

    // Depth profile (relative to surfaceY): genuinely deep with 35% wider tunnel clearances!
    float trunkDepth = randFloat(185.0f, 235.0f);
    float trunkClear = randFloat(73.0f, 97.0f);
    float mouthDepth = 56.0f;

    // 2. Entrance Chute + Tapered Main Trunk (branchId = 1)
    for (int i = 0; i < openLen; ++i) {
        float t = static_cast<float>(i + 1) / static_cast<float>(openLen);
        float ease = 0.5f - 0.5f * std::cos(t * PI);
        float floorY = buf[i].y + mouthDepth * ease;
        addLayer(i, 1, buf[i].y - 45.0f, floorY, true, false, 0);
    }
    float trunkFloorEnd = buf[fork1X - 1].y + trunkDepth;
    float trunkCeilEnd = trunkFloorEnd - trunkClear;
    for (int i = openLen; i < fork1X; ++i) {
        float t = static_cast<float>(i - openLen + 1) / static_cast<float>(std::max(1, fork1X - openLen));
        float ease = 0.5f - 0.5f * std::cos(t * PI);
        float wave = std::sin(static_cast<float>(i - openLen) * 0.22f) * 6.0f * t;
        float floorY = buf[i].y + mouthDepth + (trunkDepth - mouthDepth) * ease + wave;
        // Roof ceiling starts thin (surface + 6px) at the mouth and slopes down naturally!
        float targetCeil = trunkDepth - trunkClear;
        float ceilY = buf[i].y + 6.0f + (targetCeil - 6.0f) * ease + wave * 0.4f;
        ceilY = std::min(ceilY, floorY - 58.0f);
        addLayer(i, 1, ceilY, floorY, false, false, 0);
        trunkFloorEnd = floorY;
        trunkCeilEnd = ceilY;

        float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
        if (i == openLen + trunkLen / 2) {
            m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, 1});
        } else if (i == openLen + (3 * trunkLen) / 4 && floorY - ceilY >= 46.0f) {
            m_pendingSpawns.push_back({wx, ceilY + 21.0f, SegmentEventKind::SpawnStalactite, true, 1});
        }
    }

    // 3. Upper Branch A (branchId = 2, parent = 1) -> optionally splits at forkAX into A1 (4) and A2 (5)
    float aDepth = randFloat(125.0f, 155.0f);
    float aClear = randFloat(57.0f, 76.0f);
    int aEnd = splitA ? forkAX : a2ExitStart;
    float aLastFloor = trunkFloorEnd;
    float aLastCeil = trunkCeilEnd;

    for (int i = fork1X; i < aEnd; ++i) {
        float t = static_cast<float>(i - fork1X + 1) / static_cast<float>(std::max(1, aEnd - fork1X));
        float ease = 0.5f - 0.5f * std::cos(std::min(1.0f, t * 1.4f) * PI);
        float targetFloor = buf[i].y + aDepth + std::sin(static_cast<float>(i) * 0.18f) * 6.0f;
        float startShelf = trunkFloorEnd - 22.0f;
        float floorY = startShelf + (targetFloor - startShelf) * ease;
        float targetCeil = std::max(buf[i].y + 18.0f, floorY - aClear);
        float ceilEase = std::min(1.0f, static_cast<float>(i - fork1X) / 5.0f);
        float ceilY = trunkCeilEnd + (targetCeil - trunkCeilEnd) * ceilEase;
        ceilY = std::min(ceilY, floorY - 49.0f);
        addLayer(i, 2, ceilY, floorY, false, false, (i == fork1X) ? 1 : 0);
        aLastFloor = floorY;
        aLastCeil = ceilY;

        if (i == fork1X + aRunLen / 2) {
            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnSpike, true, 2});
        }
    }

    if (splitA && mergeA) {
        // A1 (id=4) & A2 (id=5) diverge, then A2 climbs back into A1 at mergeAEnd to share one exit!
        float a1Depth = randFloat(88.0f, 112.0f);
        float a2Depth = randFloat(180.0f, 215.0f);
        float a1LastFloor = aLastFloor;
        float a2LastFloor = aLastFloor;
        float a2LastCeil = aLastCeil;

        for (int i = forkAX; i < a2ExitStart; ++i) {
            float t1 = static_cast<float>(i - forkAX + 1) / static_cast<float>(std::max(1, a2ExitStart - forkAX));
            float ease1 = 0.5f - 0.5f * std::cos(std::min(1.0f, t1 * 2.0f) * PI);
            float f1 = (aLastFloor - 18.0f) + ((buf[i].y + a1Depth) - (aLastFloor - 18.0f)) * ease1;
            float targetC1 = std::max(buf[i].y + 18.0f, f1 - 59.0f);
            float c1Ease = std::min(1.0f, static_cast<float>(i - forkAX) / 4.0f);
            float c1 = aLastCeil + (targetC1 - aLastCeil) * c1Ease;
            c1 = std::min(c1, f1 - 49.0f);
            addLayer(i, 4, c1, f1, false, false, (i == forkAX) ? 2 : 0);
            a1LastFloor = f1;

            if (i < mergeAX) {
                float tm = static_cast<float>(i - forkAX + 1) / static_cast<float>(std::max(1, mergeAX - forkAX));
                float em = 0.5f - 0.5f * std::cos(tm * PI);
                float f2 = aLastFloor + ((buf[i].y + a2Depth) - aLastFloor) * em;
                float wedgeT = std::min(1.0f, static_cast<float>(i - forkAX) / 5.0f);
                float minC2 = aLastCeil + ((f1 + 18.0f) - aLastCeil) * wedgeT;
                float c2 = std::max(minC2, f2 - 59.0f);
                f2 = std::max(f2, c2 + 49.0f);
                addLayer(i, 5, c2, f2, false, false, (i == forkAX) ? 2 : 0);
                a2LastFloor = f2;
                a2LastCeil = c2;

                float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
                if (i == forkAX + 8) {
                    m_pendingSpawns.push_back({wx, f2, SegmentEventKind::SpawnSpike, true, 5});
                } else if (i == forkAX + 14) {
                    m_pendingSpawns.push_back({wx, f1, SegmentEventKind::SpawnEgg, true, 4});
                }
            } else if (i <= mergeAEnd) {
                // A2 merges smoothly upward into A1's tunnel!
                float tm = static_cast<float>(i - mergeAX + 1) / static_cast<float>(mergeAEnd - mergeAX + 1);
                float em = 0.5f - 0.5f * std::cos(tm * PI);
                float f2 = a2LastFloor + (f1 - a2LastFloor) * em;
                float c2 = a2LastCeil + (c1 - a2LastCeil) * em;
                addLayer(i, 5, std::min(c2, f2 - 49.0f), f2, false, false, 0);
            } else if (i == (mergeAEnd + a2ExitStart) / 2) {
                float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
                m_pendingSpawns.push_back({wx, f1, (randInt(0, 1) == 0) ? SegmentEventKind::SpawnBoulder : SegmentEventKind::SpawnCritter, true, 4});
            }
        }
        emitExitRamp(a2ExitStart, mergedAExitLen, a1LastFloor, 4, 65.0f);
    } else if (splitA) {
        // Sub-branch A1 (id=4, parent=2) exits independently
        float a1Depth = randFloat(85.0f, 112.0f);
        float a1LastFloor = aLastFloor;
        for (int i = forkAX; i < forkAX + a1Run; ++i) {
            float t = static_cast<float>(i - forkAX + 1) / static_cast<float>(a1Run);
            float ease = 0.5f - 0.5f * std::cos(t * PI);
            float floorY = (aLastFloor - 18.0f) + ((buf[i].y + a1Depth) - (aLastFloor - 18.0f)) * ease;
            float targetC = std::max(buf[i].y + 16.0f, floorY - 54.0f);
            float cEase = std::min(1.0f, static_cast<float>(i - forkAX) / 4.0f);
            float ceilY = std::min(floorY - 49.0f, aLastCeil + (targetC - aLastCeil) * cEase);
            addLayer(i, 4, ceilY, floorY, false, false, (i == forkAX) ? 2 : 0);
            a1LastFloor = floorY;
            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == forkAX + a1Run / 3) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, 4});
            } else if (i == forkAX + (2 * a1Run) / 3) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnCritter, true, 4});
            }
        }
        emitExitRamp(forkAX + a1Run, exitA1Len, a1LastFloor, 4, 57.0f);

        // Sub-branch A2 (id=5, parent=2) exits later
        float a2Depth = randFloat(185.0f, 225.0f);
        float a2LastFloor = aLastFloor;
        for (int i = forkAX; i < a2ExitStart; ++i) {
            float t = static_cast<float>(i - forkAX + 1) / static_cast<float>(a2ExitStart - forkAX);
            float ease = 0.5f - 0.5f * std::cos(std::min(1.0f, t * 2.2f) * PI);
            float floorY = aLastFloor + ((buf[i].y + a2Depth) - aLastFloor) * ease + std::sin(static_cast<float>(i) * 0.22f) * 6.0f;
            float targetCeil = std::max(buf[i].y + 122.0f, floorY - 65.0f);
            if (i < exitA1End) {
                targetCeil = std::max(targetCeil, buf[i].y + a1Depth + 18.0f);
            }
            float wedgeT = std::min(1.0f, static_cast<float>(i - forkAX) / 5.0f);
            float ceilY = aLastCeil + (targetCeil - aLastCeil) * wedgeT;
            floorY = std::max(floorY, ceilY + 52.0f);
            addLayer(i, 5, ceilY, floorY, false, false, (i == forkAX) ? 2 : 0);
            a2LastFloor = floorY;
            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == forkAX + (a2ExitStart - forkAX) / 3) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnSpike, true, 5});
            } else if (i == forkAX + (2 * (a2ExitStart - forkAX)) / 3 && floorY - ceilY >= 44.0f) {
                m_pendingSpawns.push_back({wx, ceilY + 21.0f, SegmentEventKind::SpawnStalactite, true, 5});
            } else if (i == a2ExitStart - 5) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, 5});
            }
        }
        emitExitRamp(a2ExitStart, exitA2Len, a2LastFloor, 5, 65.0f);
    } else {
        emitExitRamp(a2ExitStart, exitA2Len, aLastFloor, 2, 65.0f);
    }

    // 4. Lower Deep Branch B (branchId = 3, parent = 1): plunges MUCH deeper with 35% wider tunnels!
    float bDepth = randFloat(330.0f, 395.0f);
    float bClear = randFloat(92.0f, 124.0f);
    int bEnd = splitB ? forkBX : b2ExitStart;
    float bLastFloor = trunkFloorEnd;
    float bLastCeil = trunkCeilEnd;

    for (int i = fork1X; i < bEnd; ++i) {
        float t = static_cast<float>(i - fork1X + 1) / static_cast<float>(std::max(1, bEnd - fork1X));
        float ease = 0.5f - 0.5f * std::cos(std::min(1.0f, t * 1.6f) * PI);
        float floorY = trunkFloorEnd + ((buf[i].y + bDepth) - trunkFloorEnd) * ease + std::sin(static_cast<float>(i) * 0.14f) * 9.0f;
        float targetMinCeil = std::max(buf[i].y + 245.0f, floorY - bClear);
        float wedgeT = std::min(1.0f, static_cast<float>(i - fork1X) / 6.0f);
        float ceilY = trunkCeilEnd + (targetMinCeil - trunkCeilEnd) * wedgeT;
        floorY = std::max(floorY, ceilY + 62.0f);
        addLayer(i, 3, ceilY, floorY, false, false, (i == fork1X) ? 1 : 0);
        bLastFloor = floorY;
        bLastCeil = ceilY;

        if (i == fork1X + bRunLen / 2) {
            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnPredatorDino, true, 3});
        }
    }

    if (splitB && mergeB) {
        // B1 (id=6) & B2 (id=7) diverge deep underground, then B2 climbs back into B1 at mergeBEnd for one shared exit!
        float b1Depth = randFloat(290.0f, 330.0f);
        float b2Depth = randFloat(440.0f, 515.0f);
        float b1LastFloor = bLastFloor;
        float b2LastFloor = bLastFloor;
        float b2LastCeil = bLastCeil;
        int lavaStart = (forkBX + mergeBX) / 2 - 2;
        int lavaEnd = lavaStart + 5;
        bool useLava = (biome == BiomeKind::Volcanic || randInt(0, 99) < 50);

        for (int i = forkBX; i < b2ExitStart; ++i) {
            float t1 = static_cast<float>(i - forkBX + 1) / static_cast<float>(std::max(1, b2ExitStart - forkBX));
            float ease1 = 0.5f - 0.5f * std::cos(std::min(1.0f, t1 * 1.8f) * PI);
            float f1 = (bLastFloor - 20.0f) + ((buf[i].y + b1Depth) - (bLastFloor - 20.0f)) * ease1;
            float targetC1 = (i >= exitA2End) ? std::max(buf[i].y + 30.0f, f1 - 84.0f) : std::max(buf[i].y + 245.0f, f1 - 74.0f);
            float c1Ease = std::min(1.0f, static_cast<float>(i - forkBX) / 5.0f);
            float c1 = std::min(f1 - 57.0f, bLastCeil + (targetC1 - bLastCeil) * c1Ease);
            f1 = std::max(f1, c1 + 57.0f);
            addLayer(i, 6, c1, f1, false, false, (i == forkBX) ? 3 : 0);
            b1LastFloor = f1;

            if (i < mergeBX) {
                float tm = static_cast<float>(i - forkBX + 1) / static_cast<float>(std::max(1, mergeBX - forkBX));
                float em = 0.5f - 0.5f * std::cos(std::min(1.0f, tm * 1.8f) * PI);
                float f2 = bLastFloor + ((buf[i].y + b2Depth) - bLastFloor) * em + std::sin(static_cast<float>(i) * 0.14f) * 10.0f;
                float targetC2 = std::max(f1 + 24.0f, f2 - 105.0f);
                float wedgeT = std::min(1.0f, static_cast<float>(i - forkBX) / 6.0f);
                float c2 = bLastCeil + (targetC2 - bLastCeil) * wedgeT;
                f2 = std::max(f2, c2 + 65.0f);
                bool lava = useLava && (i >= lavaStart && i < lavaEnd);
                addLayer(i, 7, c2, f2, false, lava, (i == forkBX) ? 3 : 0);
                b2LastFloor = f2;
                b2LastCeil = c2;

                float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
                if (i == forkBX + 10) {
                    m_pendingSpawns.push_back({wx, f2, SegmentEventKind::SpawnEgg, true, 7});
                } else if (i == forkBX + 18 && !lava) {
                    m_pendingSpawns.push_back({wx, f2, SegmentEventKind::SpawnSpike, true, 7});
                } else if (i == forkBX + 15) {
                    m_pendingSpawns.push_back({wx, f1, SegmentEventKind::SpawnSpike, true, 6});
                } else if (i == forkBX + 24 && f1 - c1 >= 44.0f) {
                    m_pendingSpawns.push_back({wx, c1 + 21.0f, SegmentEventKind::SpawnStalactite, true, 6});
                } else if (i == mergeBX - 8) {
                    m_pendingSpawns.push_back({wx, f2, SegmentEventKind::SpawnPredatorDino, true, 7});
                }
            } else if (i <= mergeBEnd) {
                // B2 climbs smoothly up to merge into B1!
                float tm = static_cast<float>(i - mergeBX + 1) / static_cast<float>(mergeBEnd - mergeBX + 1);
                float em = 0.5f - 0.5f * std::cos(tm * PI);
                float f2 = b2LastFloor + (f1 - b2LastFloor) * em;
                float c2 = b2LastCeil + (c1 - b2LastCeil) * em;
                addLayer(i, 7, std::min(c2, f2 - 57.0f), f2, false, false, 0);
            } else if (i == (mergeBEnd + b2ExitStart) / 2) {
                float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
                m_pendingSpawns.push_back({wx, f1, SegmentEventKind::SpawnEgg, true, 6});
            }
        }
        emitExitRamp(b2ExitStart, mergedBExitLen, b1LastFloor, 6, 84.0f);
    } else if (splitB) {
        // Sub-branch B1 (id=6, parent=3) exits independently
        float b1Depth = randFloat(290.0f, 330.0f);
        float b1LastFloor = bLastFloor;
        for (int i = b1Start; i < b1ExitStart; ++i) {
            float t = static_cast<float>(i - b1Start + 1) / static_cast<float>(b1ExitStart - b1Start);
            float ease = 0.5f - 0.5f * std::cos(std::min(1.0f, t * 1.5f) * PI);
            float floorY = (bLastFloor - 22.0f) + ((buf[i].y + b1Depth) - (bLastFloor - 22.0f)) * ease;
            float targetCeil = std::max(buf[i].y + 245.0f, floorY - 72.0f);
            if (i >= exitA2End) {
                targetCeil = std::max(buf[i].y + 28.0f, floorY - 76.0f);
            }
            float cEase = std::min(1.0f, static_cast<float>(i - b1Start) / 5.0f);
            float ceilY = std::min(floorY - 57.0f, bLastCeil + (targetCeil - bLastCeil) * cEase);
            floorY = std::max(floorY, ceilY + 57.0f);
            addLayer(i, 6, ceilY, floorY, false, false, (i == b1Start) ? 3 : 0);
            b1LastFloor = floorY;
            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == b1Start + (b1ExitStart - b1Start) / 3) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnSpike, true, 6});
            } else if (i == b1Start + (b1ExitStart - b1Start) / 2) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, 6});
            } else if (i == b1Start + (3 * (b1ExitStart - b1Start)) / 4 && floorY - ceilY >= 44.0f) {
                m_pendingSpawns.push_back({wx, ceilY + 21.0f, SegmentEventKind::SpawnStalactite, true, 6});
            }
        }
        emitExitRamp(b1ExitStart, exitB1Len, b1LastFloor, 6, 76.0f);

        // Sub-branch B2 (id=7, parent=3): Abyssal deep cavern (~440-515px below surface!)
        float b2Depth = randFloat(440.0f, 515.0f);
        float b2LastFloor = bLastFloor;
        int lavaStart = (forkBX + b2ExitStart) / 2 - 2;
        int lavaEnd = lavaStart + 5;
        bool useLava = (biome == BiomeKind::Volcanic || randInt(0, 99) < 55);

        for (int i = forkBX; i < b2ExitStart; ++i) {
            float t = static_cast<float>(i - forkBX + 1) / static_cast<float>(b2ExitStart - forkBX);
            float ease = 0.5f - 0.5f * std::cos(std::min(1.0f, t * 2.0f) * PI);
            float floorY = bLastFloor + ((buf[i].y + b2Depth) - bLastFloor) * ease + std::sin(static_cast<float>(i) * 0.12f) * 14.0f;
            float targetCeil = std::max(buf[i].y + 350.0f, floorY - 120.0f);
            if (i >= exitB1End) {
                targetCeil = std::max(buf[i].y + 42.0f, floorY - 130.0f);
            }
            float wedgeT = std::min(1.0f, static_cast<float>(i - forkBX) / 6.0f);
            float ceilY = bLastCeil + (targetCeil - bLastCeil) * wedgeT;
            floorY = std::max(floorY, ceilY + 73.0f);
            bool lava = useLava && (i >= lavaStart && i < lavaEnd);
            addLayer(i, 7, ceilY, floorY, false, lava, (i == forkBX) ? 3 : 0);
            b2LastFloor = floorY;

            float wx = currentEndX + static_cast<float>(i) * TERRAIN_STEP;
            if (i == lavaStart + 2 && useLava) {
                m_pendingSpawns.push_back({wx, floorY - 28.0f, SegmentEventKind::SpawnEgg, true, 7});
            } else if (i == forkBX + 12) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnEgg, true, 7});
            } else if (i == forkBX + 20 && !lava) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnSpike, true, 7});
            } else if (i == b2ExitStart - 10) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnPredatorDino, true, 7});
            } else if (i == forkBX + 28 && floorY - ceilY >= 46.0f) {
                m_pendingSpawns.push_back({wx, ceilY + 21.0f, SegmentEventKind::SpawnStalactite, true, 7});
            } else if (i == b2ExitStart - 20 && !lava) {
                m_pendingSpawns.push_back({wx, floorY, SegmentEventKind::SpawnBoulder, true, 7});
            }
        }
        emitExitRamp(b2ExitStart, exitB2Len, b2LastFloor, 7, 97.0f);
    } else {
        emitExitRamp(b2ExitStart, exitB2Len, bLastFloor, 3, 92.0f);
    }

    // Sort cave layers top-to-bottom at each sample and append to m_samples
    for (int i = 0; i < totalLen; ++i) {
        std::sort(buf[i].caves.begin(), buf[i].caves.end(), [](const CaveLayer& a, const CaveLayer& b) {
            return a.floorY < b.floorY;
        });
        m_samples.push_back(std::move(buf[i]));
    }

    // Landing pad at Ground Level after final exit
    for (int i = 0; i < 6; ++i) {
        appendSample(endSurfaceY, false, false, false, (i == 2) ? 1 : 0);
    }
    m_cursorY = endSurfaceY;
}

} // namespace dino
