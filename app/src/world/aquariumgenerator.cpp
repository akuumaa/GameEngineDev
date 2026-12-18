/**
 * Copyright © 2026 Alexander Hancharenka
*/

#include "app/src/world/aquariumgenerator.h"
#include "engine/src/math/noise.h"
#include "engine/src/sim/entityspawner.h"
#include "engine/src/math/random.h"

#include <fstream>
#include <string>
#include <algorithm>
#include <vector>

using Engine::Math::Noise;
using Engine::Sim::EntitySpawner;
using Engine::Sim::SpawnPoint;
using Engine::Math::Random;

namespace App
{
    void AquariumGenerator::generate(Simulation &simulation, const AquariumConfig &config, const AquariumLayout &layout, const std::string &assetRoot)
    {
        //buildFloorBlocks(simulation, config, layout);
        writeFloorMesh(config, layout, assetRoot + "/meshes/floor_generated.obj");
        EntitySpawner::spawnAt(simulation, {config.floor.entity, {0.0, 0.0, 0.0}, {}, {1.0, 1.0, 1.0}});

        buildTankFrame(simulation, layout);
        buildGlassWalls(simulation, layout);
    }

    std::vector<Vector3> AquariumGenerator::placeBubblers(const AquariumConfig &config, const AquariumLayout &layout)
    {
        const BubbleConfig &bubbles = config.bubbles;
        Random random(config.seed + 4);   // own seed layer for air stones

        std::vector<Vector3> positions = {};
        positions.reserve(static_cast<size_t>(bubbles.bubblerCount));

        for (int i = 0; i < bubbles.bubblerCount; i++)
        {
            double x = random.nextDouble(layout.tank.min.x + bubbles.margin, layout.tank.max.x - bubbles.margin);
            double y = random.nextDouble(layout.tank.min.y + bubbles.margin, layout.tank.max.y - bubbles.margin);
            positions.push_back({x, y, floorHeight(config, layout, x, y)});   // on the sand
        }
        return positions;
    }

    double AquariumGenerator::floorHeight(const AquariumConfig &config, const AquariumLayout &layout, double x, double y)
    {
        const FloorConfig &floor = config.floor;
        double tankHeight = config.tank.size.z;

        Noise dunes(config.seed + 1);
        Noise ripples(config.seed + 2);

        double depth = (x - layout.tank.min.x) / layout.tank.size().x;

        double height = tankHeight * floor.baseRatio
                      + tankHeight * floor.slopeRatio * depth
                      + dunes.fractal(x * floor.duneScale, y * floor.duneScale, floor.duneOctaves) * floor.duneHeight
                      + ripples.sample(x * floor.rippleScale, y * floor.rippleScale) * floor.rippleHeight;

        return std::clamp(height, 1.0, layout.floorTop);
    }

    void AquariumGenerator::buildFloorBlocks(Simulation &simulation, const AquariumConfig &config, const AquariumLayout &layout)
    {

        Vector3 half = layout.tank.size() * 0.5;
        double height = config.tank.size.z * config.floor.baseRatio;

        EntitySpawner::spawnAt(simulation, {
            config.floor.entity,
            {0.0, 0.0, height},
            {},
            {half.x, half.y, 1.0}
        });
    }

    void AquariumGenerator::writeFloorMesh(const AquariumConfig &config, const AquariumLayout &layout, const std::string &path)
    {
        const FloorConfig &floor = config.floor;
        int nx = floor.meshCellsX;
        int ny = floor.meshCellsY;
        double cellX = layout.tank.size().x / nx;
        double cellY = layout.tank.size().y / ny;

        std::ofstream obj(path);

        for (int j = 0; j <= ny; j++)
        {
            for (int i = 0; i <= nx; i++)
            {
                double x = layout.tank.min.x + i * cellX;
                double y = layout.tank.min.y + j * cellY;

                double slopeX = floorHeight(config, layout, x + cellX, y) - floorHeight(config, layout, x - cellX, y);
                double slopeY = floorHeight(config, layout, x, y + cellY) - floorHeight(config, layout, x, y - cellY);
                Vector3 normal = Vector3::normalize({-slopeX / (2.0 * cellX), -slopeY / (2.0 * cellY), 1.0});

                obj << "v "  << x << " " << y << " " << floorHeight(config, layout, x, y) << "\n";
                obj << "vt " << x / floor.textureTile << " " << y / floor.textureTile << "\n";
                obj << "vn " << normal.x << " " << normal.y << " " << normal.z << "\n";
            }
        }

        auto corner = [nx](int i, int j)
        {
            std::string k = std::to_string(j * (nx + 1) + i + 1);   // OBJ counts from 1
            return k + "/" + k + "/" + k;
        };

        for (int j = 0; j < ny; j++)
        {
            for (int i = 0; i < nx; i++)
            {
                obj << "f " << corner(i, j) << " " << corner(i + 1, j)     << " " << corner(i + 1, j + 1) << "\n";
                obj << "f " << corner(i, j) << " " << corner(i + 1, j + 1) << " " << corner(i, j + 1)     << "\n";
            }
        }
    }

    SpawnConfig AquariumGenerator::fishSpawnConfig(const AquariumConfig &config, const AquariumLayout &layout)
    {
        const FishConfig &fish = config.fish;
        double waterHalf = (layout.surfaceHeight - layout.floorTop) * 0.5;

        return {
            .seed        = config.seed + 3,   // eigene Seed-Ebene, +3 ist noch frei
            .count       = fish.count,
            .entityPaths = fish.entities,
            .shape       = SpawnShape::Box,
            .center      = {0.0, 0.0, layout.floorTop + waterHalf},
            .boxExtentX  = layout.tank.size().x * 0.5 - fish.margin,
            .boxExtentY  = layout.tank.size().y * 0.5 - fish.margin,
            .heightMin   = -waterHalf + fish.margin,
            .heightMax   =  waterHalf - fish.margin,
            .scaleMin    = fish.scaleMin,
            .scaleMax    = fish.scaleMax,
            .randomYaw       = true,
            .randomPitchRoll = false,   // Fische schwimmen nicht auf dem Rücken
        };
    }

    void AquariumGenerator::buildTankFrame(Simulation &simulation, const AquariumLayout &layout)
    {
        const std::string bar = "entities/cuberef.entity";
        Vector3 c = layout.tank.center();
        Vector3 h = layout.tank.size() * 0.5;
        double t = 2.0;

        std::vector<SpawnPoint> bars = {};
        for (double sx : {-1.0, 1.0})
        {
            for (double sy : {-1.0, 1.0})
            {
                bars.push_back({bar, {c.x + sx * h.x, c.y + sy * h.y, c.z}, {}, {t, t, h.z}});
            }
            for (double sz : {-1.0, 1.0})
            {
                bars.push_back({bar, {c.x + sx * h.x, c.y, c.z + sz * h.z}, {}, {t, h.y, t}});
            }
        }
        for (double sy : {-1.0, 1.0})
        {
            for (double sz : {-1.0, 1.0})
            {
                bars.push_back({bar, {c.x, c.y + sy * h.y, c.z + sz * h.z}, {}, {h.x, t, t}});
            }
        }

        for (const SpawnPoint &point : bars) EntitySpawner::spawnAt(simulation, point);
    }

    void AquariumGenerator::buildGlassWalls(Simulation &simulation, const AquariumLayout &layout)
    {
        const std::string glass = "entities/glass.entity";
        Vector3 c = layout.tank.center();
        Vector3 h = layout.tank.size() * 0.5;
        double t = 0.5;

        std::vector<SpawnPoint> walls = {
            {glass, {c.x + h.x, c.y, c.z}, {}, {t, h.y, h.z}},
            {glass, {c.x - h.x, c.y, c.z}, {}, {t, h.y, h.z}},
            {glass, {c.x, c.y + h.y, c.z}, {}, {h.x, t, h.z}},
            {glass, {c.x, c.y - h.y, c.z}, {}, {h.x, t, h.z}},
        };

        for (const SpawnPoint &point : walls) EntitySpawner::spawnAt(simulation, point);
    }
}