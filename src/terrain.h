#pragma once

#include <glm/glm.hpp>
#include <map>
#include <memory>
#include "mesh.h"
#include "texture.h"

class TerrainParameters
{
   public:
    int   subdivisions         = 60;
    float tileSize             = 30.0f;
    int   renderDistance       = 3;
    float textureScale         = 25.0f;
    bool  useProceduralTerrain = true;
    bool  useInfiniteTerrain   = true;
};

class TerrainMaterial
{
   public:
    TerrainMaterial(const std::string& terrainName);
    Texture m_albedo;
    Texture m_normal;
    Texture m_specular;
    Texture m_roughness;
    Texture m_ao;
};

class Terrain
{
   public:
    Terrain(TerrainParameters params);

    void update(const glm::vec3& cameraPos);
    void render(const Shader& shader);

    void setParameters(TerrainParameters params);

    static float getTerrainHeight(float x, float z, bool useProceduralTerrain);
    const std::map<std::pair<int, int>, std::unique_ptr<GPUMesh>>& getTiles() const { return m_tiles; }

    void addMaterial(const std::string& terrainName);
    void bindMaterial(const Shader& shader, int baseSlot = 0) const;

   private:
    int                          m_subdivisions;
    float                        m_tileSize;
    int                          m_renderDistance;
    float                        m_textureScale;
    bool                         m_generated = false;
    bool                         m_useProceduralTerrain;
    bool                         m_useInfiniteTerrain;
    std::vector<TerrainMaterial> m_materials;

    std::map<std::pair<int, int>, std::unique_ptr<GPUMesh>> m_tiles;
    int                                                     m_lastCameraTileX = -1;
    int                                                     m_lastCameraTileZ = -1;

    GPUMesh createTileMesh(int gridX, int gridZ);
    void    loadTiles(int centerTileX, int centerTileZ);
    void    unloadTiles(int centerTileX, int centerTileZ);
};