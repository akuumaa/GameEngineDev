/**
 * Copyright © 2026 Alexander Hancharenka
*/

#pragma once

#include "app/src/world/aquariumconfig.h"
#include "engine/src/sim/simulation.h"
#include "engine/src/sim/entityspawner.h"

#include <vector>

using Engine::Sim::Simulation;
using Engine::Sim::SpawnConfig;
using Engine::Sim::SpawnShape;

namespace App
{
    class AquariumGenerator
    {
      public:
        static void generate(Simulation &simulation, const AquariumConfig &config, const AquariumLayout &layout, const std::string &assetRoot);

        static double floorHeight(const AquariumConfig &config, const AquariumLayout &layout, double x, double y);

        /// Air stone positions on the sand. Same seed → same positions.
        static std::vector<Vector3> placeBubblers(const AquariumConfig &config, const AquariumLayout &layout);

        static SpawnConfig fishSpawnConfig(const AquariumConfig &config, const AquariumLayout &layout);

      private:
        static void buildFloorBlocks(Simulation &simulation, const AquariumConfig &config, const AquariumLayout &layout);

        static void writeFloorMesh(const AquariumConfig &config, const AquariumLayout &layout, const std::string &path);

        static void buildTankFrame(Simulation &simulation, const AquariumLayout &layout);
        static void buildGlassWalls(Simulation &simulation, const AquariumLayout &layout);
    };
}