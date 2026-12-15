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

#include "engine/src/video/mesh.h"

#include "engine/src/core/application.h"
#include "engine/src/math/vector3.h"

#include <glad/glad.h>
#include <iostream>
#include <sstream>
#include <chrono>

using Engine::Core::Application;
using Engine::Math::Vector3;

namespace Engine::Video
{
    std::shared_ptr<Mesh> Mesh::create(const std::string &filename)
    {
        return cache.get(filename, [filename]()
        {
            auto mesh = std::shared_ptr<Mesh>(new Mesh());
            MeshData data = { filename };

            std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
            bool success = readFile(data);
            if (!success) return mesh;
            std::chrono::duration<double, std::milli> readTime = std::chrono::steady_clock::now() - start;

            start = std::chrono::steady_clock::now();
            createMesh(*mesh, data);
            std::chrono::duration<double, std::milli> uploadTime = std::chrono::steady_clock::now() - start;

            std::cout << "  Mesh " + filename + ": parsing " + std::to_string(readTime.count())
                         + " ms, upload " + std::to_string(uploadTime.count()) + " ms" << std::endl;
            return mesh;
        });
    }

    bool Mesh::readFile(MeshData &data)
    {
        auto file = Application::load(data.filename);
        if (!file) return false;

        std::string line;
        while (getline(*file, line))
        {
            std::istringstream lineStream(line);
            std::string type;
            lineStream >> type;

            if (type == "v")
            {
                std::array<float, 3> position = {};
                lineStream >> position[0] >> position[1] >> position[2];
                data.positions.push_back(position);
            }
            else if (type == "vt")
            {
                std::array<float, 2> texCoord = {};
                lineStream >> texCoord[0] >> texCoord[1];
                data.texCoords.push_back(texCoord);
            }
            else if (type == "vn")
            {
                std::array<float, 3> normal = {};
                lineStream >> normal[0] >> normal[1] >> normal[2];
                data.normals.push_back(normal);
            }
            else if (type == "f")
            {
                std::vector<uint32_t> face;
                std::string token;

                while (lineStream >> token)
                {
                    if (data.vertexIndices.contains(token))
                    {
                        face.push_back(data.vertexIndices.at(token));
                        continue;
                    }

                    Vertex vertex = {};
                    std::istringstream tokenStream(token);
                    std::string index;

                    for (int component = 0; component < 3 && getline(tokenStream, index, '/'); component++)
                    {
                        if (index.find_first_not_of("0123456789") != std::string::npos) continue;

                        size_t i = stoul(index) - 1;
                        if (component == 0 && i < data.positions.size())
                        {
                            vertex.position = data.positions[i];
                        }
                        else if (component == 1 && i < data.texCoords.size())
                        {
                            vertex.texCoord = data.texCoords[i];
                        }
                        else if (component == 2 && i < data.normals.size())
                        {
                            vertex.normal = data.normals[i];
                        }
                    }

                    uint32_t newIndex = static_cast<uint32_t>(data.vertices.size());
                    data.vertices.push_back(vertex);
                    data.vertexIndices[token] = newIndex;
                    face.push_back(newIndex);
                    //face.push_back(vertex);
                }

                for (size_t i = 2; i < face.size(); i++)
                {
                    data.indices.push_back(face[0]);
                    data.indices.push_back(face[i - 1]);
                    data.indices.push_back(face[i]);
                }
            }
        }

        if (data.indices.empty())
        {
            std::cout << "! Failed to read mesh " + data.filename + ": no faces" << std::endl;
            return false;
        }

        for (size_t i = 0; i < data.indices.size(); i += 3)
        {
            Vertex &a = data.vertices[data.indices[i]];
            Vertex &b = data.vertices[data.indices[i + 1]];
            Vertex &c = data.vertices[data.indices[i + 2]];

            Vector3 edge1 = {b.position[0] - a.position[0], b.position[1] - a.position[1], b.position[2] - a.position[2]};
            Vector3 edge2 = {c.position[0] - a.position[0], c.position[1] - a.position[1], c.position[2] - a.position[2]};

            double du1 = b.texCoord[0] - a.texCoord[0];
            double dv1 = b.texCoord[1] - a.texCoord[1];
            double du2 = c.texCoord[0] - a.texCoord[0];
            double dv2 = c.texCoord[1] - a.texCoord[1];

            double determinant = du1 * dv2 - du2 * dv1;
            if (determinant == 0.0) continue;

            Vector3 tangent = Vector3::normalize((edge1 * dv2 - edge2 * dv1) / determinant);
            Vector3 bitangent = Vector3::normalize((edge2 * du1 - edge1 * du2) / determinant);

            a.tangent = {(float)tangent.x, (float)tangent.y, (float)tangent.z};
            a.bitangent = {(float)bitangent.x, (float)bitangent.y, (float)bitangent.z};
            b.tangent = a.tangent;
            b.bitangent = a.bitangent;
            c.tangent = a.tangent;
            c.bitangent = a.bitangent;
        }

        return true;
    }

    void Mesh::createMesh(Mesh &mesh, MeshData &data)
    {
        while (glGetError() != GL_NO_ERROR) { }

        glGenVertexArrays(1, &mesh.vertexArrayId);
        glBindVertexArray(mesh.vertexArrayId);

        glGenBuffers(1, &mesh.vertexBufferId);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexBufferId);
        glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(Vertex), data.vertices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, texCoord));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, tangent));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, bitangent));
        glEnableVertexAttribArray(4);

        glGenBuffers(1, &mesh.indexBufferId);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.indexBufferId);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(uint32_t), data.indices.data(), GL_STATIC_DRAW);

        glBindVertexArray(0);

        if (glGetError() != GL_NO_ERROR)
        {
            std::cout << "! Failed to create mesh " + data.filename << std::endl;
            return;
        }

        mesh.vertexCount = data.vertices.size();
        mesh.indexCount = data.indices.size();

        std::cout << "  Mesh " << data.filename << ": " << data.vertices.size() << " vertices, " << data.indices.size() << " indices, " << (data.vertices.size() * sizeof(Vertex) + data.indices.size() * sizeof(uint32_t)) << " bytes" << std::endl;
    }

    void Mesh::draw() const
    {
        glBindVertexArray(vertexArrayId);
        glDrawElements(GL_TRIANGLES, static_cast<int>(indexCount), GL_UNSIGNED_INT, (void *)0);
    }

    Mesh::~Mesh()
    {
        glDeleteVertexArrays(1, &vertexArrayId);
        glDeleteBuffers(1, &vertexBufferId);
        glDeleteBuffers(1, &indexBufferId);
    }
}
