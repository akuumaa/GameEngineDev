#version 330 core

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

out vec4 FragColor;

in VertexShaderOutput {
    vec3 FragmentPosition;
    vec2 TextureCoordinate;
    vec3 Normal;
    vec3 Tangent;
    vec3 Bitangent;
    vec3 CameraPosition;
};

uniform sampler2D AAA;
uniform sampler2D NN;
uniform sampler2D R;
uniform sampler2D O;
uniform sampler2D EEE;

uniform vec3 lightDirection = normalize(vec3(2.0, -2.0, -1.0));
uniform vec3 lightColor = vec3(1.0);
uniform float ambient = 0.25;
uniform float time = 0.0;

// Underwater look (linear colour space, gamma is applied at the end)
const vec3  waterColor       = vec3(0.02, 0.12, 0.16);
const float fogDensity       = 0.006;
const float causticScale     = 0.12;   // higher = smaller pattern
const float causticStrength  = 3.0;

float caustics(vec2 p, float t)
{
    p *= causticScale;
    float c = sin(p.x + t) + sin(p.y * 1.3 - t * 1.1) + sin((p.x + p.y) * 0.7 + t * 0.6);
    c = c / 3.0 * 0.5 + 0.5;
    return pow(c, 6.0);
}
const float pi = 3.14159265;

void main()
{
    vec3 albedo = pow(texture(AAA, TextureCoordinate).rgb, vec3(2.2));
    vec3 emission = pow(texture(EEE, TextureCoordinate).rgb, vec3(2.2));
    float occlusion = texture(O, TextureCoordinate).r;

    float roughness = max(texture(R, TextureCoordinate).r, 0.05);

    vec3 N = normalize(Normal);
    vec2 normalMap = texture(NN, TextureCoordinate).rg;
    if (length(normalMap) > 0.0 && length(Tangent) > 0.0)
    {
        vec2 xy = normalMap * 2.0 - 1.0;
        vec3 tangentSpaceNormal = vec3(xy, sqrt(max(1.0 - dot(xy, xy), 0.0)));
        N = normalize(mat3(Tangent, Bitangent, Normal) * tangentSpaceNormal);
    }

    vec3 V = normalize(CameraPosition - FragmentPosition);
    vec3 L = -lightDirection;
    vec3 H = normalize(V + L);

    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float VdotH = clamp(dot(V, H), 0.0, 1.0);

    float alpha = roughness * roughness;
    float alpha2 = alpha * alpha;
    float denominator = NdotH * NdotH * (alpha2 - 1.0) + 1.0;
    float D = alpha2 / (pi * denominator * denominator);
    float k = alpha / 2.0;
    float G = (NdotV / (NdotV * (1.0 - k) + k)) * (NdotL / (NdotL * (1.0 - k) + k));
    float F = 0.04 + 0.96 * pow(1.0 - VdotH, 5.0);

    float specular = D * G * F / max(4.0 * NdotV * NdotL, 0.000001);

    vec3 diffuse = (1.0 - F) * albedo / pi;

    vec3 direct = (diffuse + specular) * pi * NdotL;

    // Caustics: only on surfaces facing up
    float facingUp = clamp(N.z, 0.0, 1.0);
    direct *= 1.0 + causticStrength * caustics(FragmentPosition.xy, time) * facingUp;

    vec3 indirect = albedo * ambient;
    vec3 color = (direct + indirect) * lightColor * occlusion + emission;

    // Fog: the further away, the more water colour
    float dist = length(CameraPosition - FragmentPosition);
    float fog = 1.0 - exp(-dist * fogDensity);
    color = mix(color, waterColor, fog);

    FragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
