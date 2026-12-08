/**
 * Game Engine Development
 * Technische Hochschule Mittelhessen
 * Copyright © 2021-2026 Tobias Reimann
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "engine/src/video/renderer.h"

#include "engine/src/math/matrix.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstddef>
#include <glad.c>
#include <numbers>
#include <stdexcept>
#include <unordered_map>
#include <vector>

using Engine::Core::ClearCommand;
using Engine::Core::RenderItem;

namespace Engine::Video
{
    Renderer::Renderer(const std::unique_ptr<CommandBuffer> &commandBuffer, Window &window, const Settings &settings)
        : commandBuffer(commandBuffer), window(window), fieldOfView(settings.fieldOfView)
    {
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        {
            throw std::runtime_error("Failed to initialize GLAD");
        }

        glfwSwapInterval(settings.vsync ? 1 : 0);

        if (settings.msaa) glEnable(GL_MULTISAMPLE);

        glEnable(GL_DEPTH_TEST);
        // zeichnet nur von vorderseite
        glEnable(GL_CULL_FACE);

        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    }

    size_t Renderer::loadModel(const std::string &filename)
    {
        // Already loaded AND still alive → share it
        auto it = modelIds.find(filename);
        if (it != modelIds.end() && models.contains(it->second))
        {
            modelRefCounts[it->second]++;
            return it->second;
        }

        // First time, or unloaded in the meantime → load (again)
        size_t modelId = nextModelId++;
        models[modelId] = Model::create(filename);
        modelIds[filename] = modelId;
        modelRefCounts[modelId] = 1;

        return modelId;
    }

    void Renderer::unloadModel(size_t modelId)
    {
        if (!models.contains(modelId)) return;

        modelRefCounts[modelId]--;
        if (modelRefCounts[modelId] <= 0)
        {
            models.erase(modelId);
            modelRefCounts.erase(modelId);
        }
    }

    void Renderer::loadSkybox(const std::string &filename)
    {
        skybox = Model::create(filename);
    }

    void Renderer::loadSun(const std::string &sunFilename, const std::string &lensflareFilename)
    {
        sun = Model::create(sunFilename);
        lensflare = Model::create(lensflareFilename);

        glGenQueries(1, &sunQueryId);
    }

    void Renderer::draw()
    {
        int width = 0;
        int height = 0;
        window.getFramebufferSize(width, height);

        if (width != viewportWidth || height != viewportHeight)
        {
            viewportWidth = width;
            viewportHeight = height;
            viewportAspect = height > 0 ? (double)width / (double)height : 1.0;
            glViewport(0, 0, width, height);
            projectionMatrix = Matrix::perspective(fieldOfView * std::numbers::pi / 180.0, viewportAspect, nearPlane, farPlane);
        }

        const ClearCommand &clear = commandBuffer->clear;

        glClearColor(clear.red, clear.green, clear.blue, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        Matrix fixedViewMatrix = commandBuffer->viewMatrix;

        fixedViewMatrix.m41 = 0.0;
        fixedViewMatrix.m42 = 0.0;
        fixedViewMatrix.m43 = 0.0;

        if (skybox)
        {
            glDepthMask(GL_FALSE);
            skybox->draw({Matrix::identity()}, fixedViewMatrix, projectionMatrix, commandBuffer->light);

            glDepthMask(GL_TRUE);
        }

        std::unordered_map<size_t, std::vector<Matrix>> instances = {};

        for (const RenderItem &item : commandBuffer->renderItems)
        {
            instances[item.modelId].push_back(item.transform);
        }

        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);

        for (const auto &[modelId, worldMatrices] : instances)
        {
            auto it = models.find(modelId);
            if (it == models.end()) continue;

            const auto &model = it->second;
            if (model->isTransparent()) continue;
            model->draw(worldMatrices, commandBuffer->viewMatrix, projectionMatrix, commandBuffer->light);
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        for (const auto &[modelId, worldMatrices] : instances)
        {
            auto it = models.find(modelId);
            if (it == models.end()) continue;

            const auto &model = it->second;
            if (!model->isTransparent()) continue;
            model->draw(worldMatrices, commandBuffer->viewMatrix, projectionMatrix, commandBuffer->light);
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        if (sun && lensflare)
        {
            uint32_t visibleSamples = 0;
            if (glIsQuery(sunQueryId)) glGetQueryObjectuiv(sunQueryId, GL_QUERY_RESULT, &visibleSamples);

            glDisable(GL_CULL_FACE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_LEQUAL);

            glBeginQuery(GL_SAMPLES_PASSED, sunQueryId);
            sun->draw({Matrix::identity()}, fixedViewMatrix, projectionMatrix, commandBuffer->light);
            glEndQuery(GL_SAMPLES_PASSED);

            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glEnable(GL_CULL_FACE);

            int samplesPerPixel = 0;
            glGetIntegerv(GL_SAMPLES, &samplesPerPixel);

            samplesPerPixel = std::max(samplesPerPixel, 1);

            double sunBrightness = std::clamp(
                static_cast<double>(visibleSamples) /
                    (static_cast<double>(sunPointCount) * samplesPerPixel),
                0.0,
                1.0
            );

            lensflare->setFloat("SunBrightness", sunBrightness);
            lensflare->setFloat("ViewportAspect", viewportAspect);

            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);

            lensflare->draw({Matrix::identity()}, fixedViewMatrix, projectionMatrix, commandBuffer->light);

            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
        }
    }
}