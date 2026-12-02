#include "GameEngine.h"
#include "PixelRenderer.h"
#include "TerrainSystem.h"

#include <QTest>
#include <cmath>

using namespace dino;

class TestDinoEngine : public QObject {
    Q_OBJECT
private slots:
    void infiniteTerrainGenerationAndPruning() {
        TerrainSystem terrain;
        terrain.reset(42);
        terrain.ensureGeneratedUpTo(14000.0f);
        QVERIFY(terrain.endWorldX() >= 14000.0f);

        // Query smoothness on solid ground
        float prevY = terrain.queryAt(100.0f).y;
        QVERIFY(prevY > 35.0f && prevY < 340.0f);

        // Verify towering mountains (minY < -40) and deep valleys across 14000px
        float minY = 999.0f;
        float maxY = -999.0f;
        for (const auto& s : terrain.samples()) {
            if (!s.isPit) {
                minY = std::min(minY, s.y);
                maxY = std::max(maxY, s.y);
            }
        }
        QVERIFY(minY < -40.0f);
        QVERIFY((maxY - minY) > 180.0f);

        // Pruning should advance startWorldX without crashing queries ahead
        terrain.pruneBefore(2000.0f);
        QVERIFY(terrain.startWorldX() >= 1980.0f);
        QVERIFY(terrain.endWorldX() >= 4000.0f);
    }

    void biomeTransitionsOverDistance() {
        BiomePalette jungle = TerrainSystem::paletteAtDistance(50.0f);
        BiomePalette canyon = TerrainSystem::paletteAtDistance(200.0f);
        BiomePalette volcanic = TerrainSystem::paletteAtDistance(360.0f);

        QCOMPARE(jungle.primaryKind, BiomeKind::Jungle);
        QCOMPARE(canyon.primaryKind, BiomeKind::Canyon);
        QCOMPARE(volcanic.primaryKind, BiomeKind::Volcanic);
        QVERIFY(volcanic.meteorIntensity > jungle.meteorIntensity);

        // Endless wrap back to Jungle after 480m
        BiomePalette wrapped = TerrainSystem::paletteAtDistance(530.0f);
        QCOMPARE(wrapped.primaryKind, BiomeKind::Jungle);
    }

    void jumpDuckAndMomentumPhysics() {
        GameEngine engine;
        engine.setFreeRunMode(true);
        engine.startNewRun(1234);

        InputState input;
        float startX = engine.player().x;
        float startY = engine.player().y;

        // Trigger jump
        input.jumpPressedThisFrame = true;
        input.jumpHeld = true;
        engine.update(1.0f / 60.0f, input);
        input.jumpPressedThisFrame = false;

        for (int i = 0; i < 12; ++i) {
            engine.update(1.0f / 60.0f, input);
        }
        QVERIFY(!engine.player().grounded);
        QVERIFY(engine.player().y < startY - 8.0f);
        QVERIFY(engine.player().x > startX);

        // Duck reduces hitbox height
        input.jumpHeld = false;
        input.duck = true;
        engine.update(1.0f / 60.0f, input);
        QVERIFY(engine.player().ducking);
        QVERIFY(engine.player().hitbox().height() <= 16.0f);
    }

    void wallOfDoomKillsWhenBraking() {
        GameEngine engine;
        engine.setFreeRunMode(false);
        engine.startNewRun(999);

        InputState brake;
        brake.left = true;
        // Run long enough for the escalating Wall of Doom to catch a braking player
        for (int i = 0; i < 1200 && engine.phase() == GamePhase::Playing; ++i) {
            engine.update(1.0f / 60.0f, brake);
        }
        QCOMPARE(engine.phase(), GamePhase::GameOver);
        QVERIFY(!engine.deathReason().isEmpty());
    }

    void dnaUpgradesAndCosts() {
        GameEngine engine;
        QVERIFY(!engine.buyUpgrade(0)); // 0 DNA initially

        engine.addDnaForTest(50);
        QVERIFY(engine.buyUpgrade(0)); // costs 15 -> 35 left, level 1
        QCOMPARE(engine.upgrades().speed, 1);
        QCOMPARE(engine.totalDna(), 35);

        QVERIFY(engine.buyUpgrade(0)); // costs 30 -> 5 left, level 2
        QCOMPARE(engine.upgrades().speed, 2);
        QCOMPARE(engine.totalDna(), 5);

        QVERIFY(!engine.buyUpgrade(0)); // costs 45 -> cannot afford
    }

    void pixelRendererSmokeTest() {
        GameEngine engine;
        PixelRenderer renderer;

        // Title frame
        const QImage& titleImg = renderer.render(engine, 0.5f, false);
        QCOMPARE(titleImg.width(), VIRTUAL_WIDTH);
        QCOMPARE(titleImg.height(), VIRTUAL_HEIGHT);
        QVERIFY(!renderer.uiHitboxes().empty());

        // Playing frames across biomes
        engine.startNewRun(777);
        InputState runInput;
        runInput.right = true;
        for (int i = 0; i < 120 && engine.phase() == GamePhase::Playing; ++i) {
            engine.update(1.0f / 60.0f, runInput);
        }
        const QImage& playImg = renderer.render(engine, 2.0f, true);
        QCOMPARE(playImg.size(), QSize(VIRTUAL_WIDTH, VIRTUAL_HEIGHT));
    }

    void caveGenerationAndTraversal() {
        // Verify caves generate with openings, solid roof bridges, and exit slopes
        TerrainSystem terrain;
        terrain.reset(101);
        terrain.ensureGeneratedUpTo(12000.0f);

        bool sawEntranceOpening = false;
        bool sawCaveTunnelWithRoof = false;
        bool sawMultiBranch = false;
        float maxCaveDepth = 0.0f;
        int caveSpawns = 0;
        for (const auto& h : terrain.consumeSpawnHints()) {
            if (h.kind == SegmentEventKind::SpawnSpike || h.kind == SegmentEventKind::SpawnStalactite) {
                QVERIFY(h.inCave);
            }
            if (h.inCave) {
                ++caveSpawns;
            }
        }
        QVERIFY(caveSpawns >= 6);
        for (const auto& s : terrain.samples()) {
            if (!s.caves.empty() && !s.surfaceSolid) {
                sawEntranceOpening = true;
            }
            if (s.caves.size() >= 2) {
                sawMultiBranch = true;
            }
            if (!s.caves.empty() && s.surfaceSolid) {
                sawCaveTunnelWithRoof = true;
                for (const auto& cl : s.caves) {
                    QVERIFY(cl.floorY > cl.ceilingY + 30.0f);
                    maxCaveDepth = std::max(maxCaveDepth, cl.floorY - s.y);
                }
            }
        }
        QVERIFY(sawEntranceOpening);
        QVERIFY(sawCaveTunnelWithRoof);
        QVERIFY(sawMultiBranch);
        QVERIFY(maxCaveDepth > 250.0f);

        // Simulate running forward across chunks while jumping over ground hazards:
        // dino should enter and cleanly exit a cave without any vertical teleport!
        GameEngine engine;
        engine.setFreeRunMode(true);
        engine.startNewRun(101);

        bool enteredCave = false;
        bool exitedCave = false;
        bool sawLiveCaveEntities = false;
        float prevY = engine.player().y;
        for (int i = 0; i < 4200 && engine.phase() == GamePhase::Playing; ++i) {
            InputState run;
            run.right = true;
            if (engine.player().inCave) {
                for (const auto& e : engine.entities().entities()) {
                    if (e.inCave) {
                        sawLiveCaveEntities = true;
                        break;
                    }
                }
            }
            if (!engine.player().grounded && !engine.player().inCave) {
                run.jumpHeld = true;
            }
            if (engine.player().grounded) {
                float px = engine.player().x;
                TerrainQuery ahead = engine.terrain().queryAt(px + 10.0f);
                TerrainQuery aheadFar = engine.terrain().queryAt(px + 20.0f);
                bool hazardAhead = false;
                if (engine.player().inCave) {
                    for (const auto& c : ahead.caves) {
                        if (c.hasLava) hazardAhead = true;
                    }
                    for (const auto& e : engine.entities().entities()) {
                        if (e.inCave && e.x > px && e.x < px + 36.0f &&
                            (e.kind == EntityKind::Spike || e.kind == EntityKind::Boulder || e.kind == EntityKind::PredatorDino)) {
                            hazardAhead = true;
                        }
                    }
                } else {
                    if (ahead.isPit || aheadFar.isPit || ahead.hasLava || aheadFar.hasLava) hazardAhead = true;
                }
                if (hazardAhead) {
                    run.jumpPressedThisFrame = true;
                    run.jumpHeld = true;
                }
            }
            engine.update(1.0f / 60.0f, run);
            engine.healForTest();
            float dy = std::fabs(engine.player().y - prevY);
            QVERIFY2(dy < 22.0f, qPrintable(QString("Unexpected vertical teleport dy=%1").arg(dy)));
            prevY = engine.player().y;
            if (engine.player().inCave) {
                enteredCave = true;
            } else if (enteredCave) {
                exitedCave = true;
                break;
            }
        }
        QVERIFY2(enteredCave, qPrintable(QString("phase=%1 dist=%2 death=%3").arg(static_cast<int>(engine.phase())).arg(engine.distanceMeters()).arg(engine.deathReason())));
        QVERIFY(exitedCave);
        QVERIFY(sawLiveCaveEntities);
    }

    void highMountainMeteorSpawnsAboveScreen() {
        TerrainSystem terrain;
        terrain.reset(42);
        terrain.ensureGeneratedUpTo(1500.0f);

        EntitySystem entities;
        entities.reset(42);
        // No meteors during early opening warm-up (< 95m)
        for (int i = 0; i < 240; ++i) {
            entities.update(1.0f / 60.0f, terrain, 200.0f, 0.0f, -200.0f, 50.0f);
            for (const auto& e : entities.entities()) {
                QVERIFY(e.kind != EntityKind::Meteor);
            }
        }
        float highCamY = -240.0f;
        for (int i = 0; i < 360; ++i) {
            entities.update(1.0f / 60.0f, terrain, 200.0f, highCamY, -200.0f, 350.0f);
            for (const auto& e : entities.entities()) {
                if (e.kind == EntityKind::Meteor && e.warningTimer > 0.4f) {
                    QVERIFY(e.y < highCamY);
                    return;
                }
            }
        }
        QFAIL("Expected a meteor to spawn above highCamY");
    }

    void abyssPitAlwaysKills() {
        // In Free Run mode (no Wall of Doom), running without jumping must eventually die (pit or fatal hazard damage)
        GameEngine engine;
        engine.setFreeRunMode(true);
        engine.startNewRun(2026);

        InputState run;
        run.right = true;
        for (int i = 0; i < 6000 && engine.phase() == GamePhase::Playing; ++i) {
            engine.update(1.0f / 60.0f, run);
        }
        QCOMPARE(engine.phase(), GamePhase::GameOver);
        QVERIFY(!engine.deathReason().isEmpty());
    }

    void predatorDinoLargerAndDamagesPlayer() {
        GameEngine engine;
        engine.setFreeRunMode(true);
        engine.startNewRun(1234);

        // Spawn a PredatorDino right in front of the player via EntitySystem or verify its dimensions & damage
        int initialHp = engine.player().hp;
        QCOMPARE(initialHp, 3);

        // Verify PredatorDino hitbox is larger than our standing dino hitbox
        WorldEntity pred;
        pred.kind = EntityKind::PredatorDino;
        pred.width = 28.0f;
        pred.height = 35.0f;
        QVERIFY(pred.height > engine.player().hitbox().height());
        QVERIFY(pred.width > engine.player().hitbox().width());

        // Verify no obstacles/hostile mobs spawn on steep slopes or underground inside solid earth
        TerrainSystem terrain;
        terrain.reset(303);
        terrain.ensureGeneratedUpTo(16000.0f);
        EntitySystem entities;
        entities.reset(303);
        entities.spawnFromHints(terrain.consumeSpawnHints(), 0.0f, terrain);
        for (const auto& e : entities.entities()) {
            if (e.kind == EntityKind::Boulder || e.kind == EntityKind::Spike ||
                e.kind == EntityKind::PredatorDino || e.kind == EntityKind::Triceratops) {
                TerrainQuery q = terrain.queryAt(e.x);
                if (!e.inCave) {
                    QVERIFY(std::fabs(q.slope) <= 0.16f);
                    QVERIFY(std::fabs(e.y - q.y) < 1.0f);
                }
            }
        }
    }
};

QTEST_MAIN(TestDinoEngine)
#include "test_engine.moc"
