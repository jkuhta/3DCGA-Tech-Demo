#include "terrain.h"
#include <cmath>
#include <iostream>
#include <random>

#include "fmt/format.h"

static void accumulateTangents(Mesh& mesh)
{
    for (auto& v : mesh.vertices)
    {
        v.tangent   = glm::vec3(0);
        v.bitangent = glm::vec3(0);
    }

    for (auto& tri : mesh.triangles)
    {
        Vertex& v0 = mesh.vertices[tri[0]];
        Vertex& v1 = mesh.vertices[tri[1]];
        Vertex& v2 = mesh.vertices[tri[2]];

        glm::vec3 p0 = v0.position, p1 = v1.position, p2 = v2.position;
        glm::vec2 uv0 = v0.texCoord, uv1 = v1.texCoord, uv2 = v2.texCoord;

        glm::vec3 dp1 = p1 - p0, dp2 = p2 - p0;
        glm::vec2 duv1 = uv1 - uv0, duv2 = uv2 - uv0;

        float     r = 1.0f / (duv1.x * duv2.y - duv1.y * duv2.x + 1e-20f);
        glm::vec3 T = (dp1 * duv2.y - dp2 * duv1.y) * r;
        glm::vec3 B = (dp2 * duv1.x - dp1 * duv2.x) * r;

        v0.tangent += T;
        v1.tangent += T;
        v2.tangent += T;
        v0.bitangent += B;
        v1.bitangent += B;
        v2.bitangent += B;
    }
    for (auto& v : mesh.vertices)
    {
        glm::vec3 n = glm::normalize(v.normal);
        glm::vec3 t = glm::normalize(v.tangent - n * glm::dot(n, v.tangent));
        glm::vec3 b = glm::normalize(glm::cross(n, t));
        v.tangent   = t;
        v.bitangent = b;
    }
}

Terrain::Terrain(TerrainParameters params)
    : m_subdivisions(params.subdivisions),
      m_tileSize(params.tileSize),
      m_renderDistance(params.renderDistance),
      m_textureScale(params.textureScale),
      m_useProceduralTerrain(params.useProceduralTerrain),
      m_useInfiniteTerrain(params.useInfiniteTerrain)

{
}

void Terrain::update(const glm::vec3& cameraPos)
{
    // Calculate indices of a tile below camera
    int cameraTileX = int(floor(cameraPos.x / m_tileSize));
    int cameraTileZ = int(floor(cameraPos.z / m_tileSize));

    // If infinite terrain is disabled, only generate once
    if (!m_useInfiniteTerrain)
    {
        if (!m_generated)
        {
            m_renderDistance = 1;
            loadTiles(cameraTileX, cameraTileZ);
            m_generated = true;
        }
        return;
    }

    // Infinite terrain mode: dynamically load/unload as camera moves
    if (!m_generated || m_tiles.empty() || cameraTileX != m_lastCameraTileX || cameraTileZ != m_lastCameraTileZ)
    {
        loadTiles(cameraTileX, cameraTileZ);
        unloadTiles(cameraTileX, cameraTileZ);

        m_lastCameraTileX = cameraTileX;
        m_lastCameraTileZ = cameraTileZ;
        m_generated       = true;
    }
}

void Terrain::render(const Shader& shader)
{
    for (auto& pair : m_tiles)
    {
        pair.second->draw(shader);
    }
}

void Terrain::setParameters(TerrainParameters params)
{
    m_subdivisions         = params.subdivisions;
    m_tileSize             = params.tileSize;
    m_renderDistance       = params.renderDistance;
    m_textureScale         = params.textureScale;
    m_useProceduralTerrain = params.useProceduralTerrain;
    m_useInfiniteTerrain   = params.useInfiniteTerrain;
    m_generated            = false;
    m_tiles.clear();
}

float rand2D(int x, int z)
{
    // simple pseudo-random generator
    return glm::fract(sin(x * 127.1f + z * 311.7f) * 43758.5453f);
}

static int perm[512];

static void initPerm()
{
    static bool initialized = false;
    if (initialized)
        return;
    initialized = true;

    int p[256];
    for (int i = 0; i < 256; ++i)
        p[i] = i;

    std::shuffle(std::begin(p), std::end(p), std::default_random_engine(1337));

    for (int i = 0; i < 512; ++i)
        perm[i] = p[i & 255];
}

float valueNoise(float x, float z)
{
    int   ix = static_cast<int>(std::floor(x));
    int   iz = static_cast<int>(std::floor(z));
    float fx = x - ix;
    float fz = z - iz;

    // Random values at corners
    float v00 = rand2D(ix, iz);
    float v10 = rand2D(ix + 1, iz);
    float v01 = rand2D(ix, iz + 1);
    float v11 = rand2D(ix + 1, iz + 1);

    // Smooth interpolation
    float u = fx * fx * (3.0f - 2.0f * fx);
    float v = fz * fz * (3.0f - 2.0f * fz);

    float low  = glm::mix(v00, v10, u);
    float high = glm::mix(v01, v11, u);
    return glm::mix(low, high, v);
}

// Fade function as defined by Ken Perlin
static float fade(float t)
{
    return t * t * t * (t * (t * 6 - 15) + 10);
}

// Linear interpolation
static float lerp(float a, float b, float t)
{
    return a + t * (b - a);
}

static float grad(int hash, float x, float y)
{
    int   h = hash & 3;
    float u = h < 2 ? x : y;
    float v = h < 2 ? y : x;
    return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
}

static float perlin2D(float x, float y)
{
    initPerm();

    int X = static_cast<int>(std::floor(x)) & 255;
    int Y = static_cast<int>(std::floor(y)) & 255;

    x -= std::floor(x);
    y -= std::floor(y);

    float u = fade(x);
    float v = fade(y);

    int aa = perm[X + perm[Y]];
    int ab = perm[X + perm[Y + 1]];
    int ba = perm[X + 1 + perm[Y]];
    int bb = perm[X + 1 + perm[Y + 1]];

    float res =
        lerp(lerp(grad(aa, x, y), grad(ba, x - 1, y), u), lerp(grad(ab, x, y - 1), grad(bb, x - 1, y - 1), u), v);

    return (res + 1.0f) * 0.5f;
}

// Fractal Brownian Motion
static float fbm(float x, float z)
{
    float total       = 0.0f;
    float amplitude   = 1.3f;
    float frequency   = 0.030f;
    float persistence = 0.5f;

    for (int i = 0; i < 6; ++i)
    {
        total += perlin2D(x * frequency, z * frequency) * amplitude;
        frequency *= 2.0f;
        amplitude *= persistence;
    }

    return total;
}

float Terrain::getTerrainHeight(float x, float z, bool useProceduralTerrain)
{
    if (!useProceduralTerrain)
        return 0.0f;

    float distance = glm::length(glm::vec2(x, z));

    // FBM with Perlin noise
    float baseHeight = fbm(x, z) * 10.0f;

    // Flat valley in center
    const float flatRadius = 10.0f;
    const float fadeRadius = 30.0f;

    // Compute smooth radial transition factor
    float t = glm::clamp((distance - flatRadius) / fadeRadius, 0.0f, 1.0f);
    t       = t * t * (3.0f - 2.0f * t);  // smoothstep

    // Add a gentle asymmetry: slightly higher on +x side
    float bias = x * 0.3f;

    return glm::mix(0.0f, baseHeight + bias, t);
}

GPUMesh Terrain::createTileMesh(int gridX, int gridZ)
{
    Mesh mesh;

    const float step    = m_tileSize / (m_subdivisions - 1);
    const float offsetX = gridX * m_tileSize;
    const float offsetZ = gridZ * m_tileSize;

    // Create vertices
    for (int z = 0; z < m_subdivisions; z++)
    {
        for (int x = 0; x < m_subdivisions; x++)
        {
            Vertex v;
            float  worldX = offsetX + x * step;
            float  worldZ = offsetZ + z * step;
            v.position    = glm::vec3(worldX, getTerrainHeight(worldX, worldZ, m_useProceduralTerrain), worldZ);
            v.normal      = glm::vec3(0.0f);
            v.texCoord    = glm::vec2(worldX / m_textureScale, worldZ / m_textureScale);

            mesh.vertices.push_back(v);
        }
    }

    // Create triangles
    for (int z = 0; z < m_subdivisions - 1; z++)
    {
        for (int x = 0; x < m_subdivisions - 1; x++)
        {
            int topLeft     = z * m_subdivisions + x;
            int topRight    = topLeft + 1;
            int bottomLeft  = (z + 1) * m_subdivisions + x;
            int bottomRight = bottomLeft + 1;

            mesh.triangles.emplace_back(topLeft, bottomLeft, topRight);
            mesh.triangles.emplace_back(topRight, bottomLeft, bottomRight);
        }
    }

    // Compute normals
    for (auto& triangle : mesh.triangles)
    {
        Vertex& v0 = mesh.vertices[triangle[0]];
        Vertex& v1 = mesh.vertices[triangle[1]];
        Vertex& v2 = mesh.vertices[triangle[2]];

        glm::vec3 edge1  = v1.position - v0.position;
        glm::vec3 edge2  = v2.position - v0.position;
        glm::vec3 normal = glm::normalize(glm::cross(edge1, edge2));

        v0.normal += normal;
        v1.normal += normal;
        v2.normal += normal;
    }

    // Normalize all vertex normals
    for (auto& v : mesh.vertices)
    {
        v.normal = glm::normalize(v.normal);
    }

    accumulateTangents(mesh);

    mesh.material.kd        = glm::vec3(0.8f, 0.8f, 0.8f);
    mesh.material.ks        = glm::vec3(0.04f, 0.04f, 0.04f);
    mesh.material.shininess = 8.0f;
    return GPUMesh(mesh);
}

void Terrain::loadTiles(int centerTileX, int centerTileZ)
{
    for (int z = centerTileZ - m_renderDistance; z <= centerTileZ + m_renderDistance; z++)
    {
        for (int x = centerTileX - m_renderDistance; x <= centerTileX + m_renderDistance; x++)
        {
            auto key = std::make_pair(x, z);
            if (!m_tiles.contains(key))
            {
                // Create a new tile if it is not yet created and in the visible distance
                m_tiles[key] = std::make_unique<GPUMesh>(createTileMesh(x, z));
            }
        }
    }
}

void Terrain::unloadTiles(int centerTileX, int centerTileZ)
{
    int maxDist = m_renderDistance + 1;

    auto it = m_tiles.begin();
    while (it != m_tiles.end())
    {
        int dx = abs(it->first.first - centerTileX);
        int dz = abs(it->first.second - centerTileZ);

        if (dx > maxDist || dz > maxDist)
        {
            it = m_tiles.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

TerrainMaterial::TerrainMaterial(const std::string& terrainName)
    : m_albedo(fmt::format("{}resources/terrain/{}/{}_Albedo.jpg", RESOURCE_ROOT, terrainName, terrainName)),
      m_normal(fmt::format("{}resources/terrain/{}/{}_Normal.jpg", RESOURCE_ROOT, terrainName, terrainName)),
      m_specular(fmt::format("{}resources/terrain/{}/{}_Specular.jpg", RESOURCE_ROOT, terrainName, terrainName)),
      m_roughness(fmt::format("{}resources/terrain/{}/{}_Roughness.jpg", RESOURCE_ROOT, terrainName, terrainName)),
      m_ao(fmt::format("{}resources/terrain/{}/{}_AmbientOcclusion.jpg", RESOURCE_ROOT, terrainName, terrainName))
{
}

void Terrain::addMaterial(const std::string& terrainName)
{
    m_materials.emplace_back(terrainName);
}

void Terrain::bindMaterial(const Shader& shader, int baseSlot) const
{
    int index = 0;
    int slot  = baseSlot;
    for (const auto& material : m_materials)
    {
        std::string base = fmt::format("terrainMaterials[{}].", index);

        material.m_albedo.bind(GL_TEXTURE0 + slot);
        glUniform1i(shader.getUniformLocation(base + "mat_albedo"), slot);
        slot++;

        material.m_normal.bind(GL_TEXTURE0 + slot);
        glUniform1i(shader.getUniformLocation(base + "mat_normal"), slot);
        slot++;

        material.m_specular.bind(GL_TEXTURE0 + slot);
        glUniform1i(shader.getUniformLocation(base + "mat_specular"), slot);
        slot++;

        material.m_roughness.bind(GL_TEXTURE0 + slot);
        glUniform1i(shader.getUniformLocation(base + "mat_roughness"), slot);
        slot++;

        material.m_ao.bind(GL_TEXTURE0 + slot);
        glUniform1i(shader.getUniformLocation(base + "mat_ao"), slot);
        slot++;

        index++;
    }
}
