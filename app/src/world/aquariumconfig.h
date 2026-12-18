/**
 * Copyright © 2026 Alexander Hancharenka
*/
#pragma once

#include "engine/src/math/vector3.h"
#include "engine/src/math/bounds.h"

#include <cstdint>
#include <string>
#include <vector>

using Engine::Math::Bounds;
using Engine::Math::Vector3;

namespace App 
{
    //TODO Seedlayer hinzufügen für bessere übersicht

    namespace App::SeedLayer
    {
        constexpr uint32_t Dunes      = 1;
        constexpr uint32_t Ripples    = 2;
        constexpr uint32_t Fish       = 3;
        constexpr uint32_t AirStones  = 4;
        constexpr uint32_t BubbleSize = 5;
        constexpr uint32_t Bubbles    = 100;
        constexpr uint32_t BubbleStride = 1000;
    }

    struct TankConfig
    {
        Vector3 size = {800.0, 400.0, 500.0};
    };

    struct FloorConfig
    {
        double baseRatio = 0.02;
        double slopeRatio = 0.04;

        double duneScale = 0.008;
        double duneHeight = 15.0;
        int duneOctaves = 4;

        double rippleScale = 0.08;
        double rippleHeight = 2.0;

        int meshCellsX = 256;
        int meshCellsY = 128;

        double textureTile = 50.0;

        std::string entity = "entities/floor.entity";
    };

    struct BubbleConfig
    {
        int bubblerCount = 3;           /// air stones, placed from the world seed
        int bubblesPerBubbler = 12;     /// pool size per air stone (reused, never deleted)
        double margin = 40.0;           /// keep air stones away from the glass
        double jitter = 4.0;            /// random offset around the air stone
        double sizeMin = 1.0;
        double sizeMax = 3.0;
    };

    struct FishConfig
    {
        int count = 250;
        std::vector<std::string> entities = {"entities/fish.entity"};
        double margin = 10.0;
        double scaleMin = 0.5;
        double scaleMax = 2.0;
    };

    struct AquariumConfig
    {
        uint32_t seed = 1337;
        TankConfig tank = {};
        double waterFillRatio = 0.8;
        double floorMaxRatio = 0.2;
        double shipSpawnRatio = 0.3;
        FloorConfig floor = {};
        BubbleConfig bubbles = {};
        FishConfig fish = {};
    };
    
    struct AquariumLayout
    {
        Bounds tank = {};
        double floorTop = 0.0;
        double surfaceHeight = 0.0;
        Vector3 shipSpawn = {};

        static AquariumLayout from (const AquariumConfig &config)
        {
            AquariumLayout l;
            Vector3 half = config.tank.size * 0.5;
            l.tank = {{-half.x, -half.y, 0.0}, {half.x, half.y, config.tank.size.z}};
            l.floorTop      = config.tank.size.z * config.floorMaxRatio;
            l.surfaceHeight = config.tank.size.z * config.waterFillRatio;
            l.shipSpawn     = {0.0, 0.0, l.floorTop + (l.surfaceHeight - l.floorTop) * config.shipSpawnRatio};
            return l;
        }

        bool isUnderwater(const Vector3 &point) const { return point.z < surfaceHeight; }
    };
}