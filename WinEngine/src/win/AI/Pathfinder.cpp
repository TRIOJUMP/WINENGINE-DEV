#include <win/AI/Pathfinder.hpp>
#include <win/Graphics/MapLoader.hpp>
#include <Recast.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <DetourCommon.h>
#include <DetourStatus.h>
#include <iostream>
#include <cmath>
#include <cstring>
#include <cfloat>
#include <algorithm>
#include <limits>

namespace win {

class RecastContext : public rcContext {
public:
    RecastContext() : rcContext(true) {}
    virtual void doLog(const rcLogCategory category, const char* msg, const int len) override {
        (void)category; (void)len;
        std::cout << "[Recast] " << msg << std::endl;
    }
    virtual void doResetLog() override {}
    virtual void doResetTimers() override {}
};

struct Pathfinder::Impl {
    RecastContext ctx;
    dtNavMesh* navMesh = nullptr;
    dtNavMeshQuery* navQuery = nullptr;
    dtQueryFilter* filter = nullptr;
    NavMeshConfig config;
    std::vector<DynamicObstacle> obstacles;
    std::vector<sf::Vector3f> baseVertices;
    std::vector<int> baseTriangles;
    std::vector<CollisionData> blocks;
    bool obstaclesDirty = false;
    bool isRebuilding = false;
    bool keepBlocks = false;
    bool debugEnabled = false;
    sf::Color debugColor = sf::Color::Cyan;
    std::vector<sf::Vector2f> debugPath;

    static void appendBlockingBox(std::vector<sf::Vector3f>& verts, std::vector<int>& tris,
                                  float x, float z, float w, float d, float height) {
        int base = static_cast<int>(verts.size());
        verts.push_back({x,     0.f,    z});
        verts.push_back({x + w, 0.f,    z});
        verts.push_back({x + w, 0.f,    z + d});
        verts.push_back({x,     0.f,    z + d});
        verts.push_back({x,     height, z});
        verts.push_back({x + w, height, z});
        verts.push_back({x + w, height, z + d});
        verts.push_back({x,     height, z + d});

        auto quad = [&](int a, int b, int c, int e) {
            tris.push_back(base + a); tris.push_back(base + b); tris.push_back(base + c);
            tris.push_back(base + a); tris.push_back(base + c); tris.push_back(base + e);
        };
        // Pas de face superieure walkable sur un obstacle bloquant
        quad(0, 4, 5, 1);
        quad(1, 5, 6, 2);
        quad(2, 6, 7, 3);
        quad(3, 7, 4, 0);
    }

    ~Impl() {
        if (filter) { delete filter; filter = nullptr; }
        if (navQuery) { dtFreeNavMeshQuery(navQuery); navQuery = nullptr; }
        if (navMesh) { dtFreeNavMesh(navMesh); navMesh = nullptr; }
    }

    void toRecastPos(const sf::Vector2f& pos, float* out) const {
        out[0] = pos.x; out[1] = 0.f; out[2] = pos.y;
    }
    void toRecastPos(const sf::Vector3f& pos, float* out) const {
        out[0] = pos.x; out[1] = pos.y; out[2] = pos.z;
    }
    sf::Vector2f fromRecastPos2D(const float* in) const { return {in[0], in[2]}; }
    sf::Vector3f fromRecastPos3D(const float* in) const { return {in[0], in[1], in[2]}; }
};

Pathfinder::Pathfinder()
    : m_impl(std::make_unique<Impl>())
    , m_offset(0, 0)
    , m_initialized(false) {}

Pathfinder::~Pathfinder() = default;

bool Pathfinder::init(const NavMeshConfig& config) {
    const float configValues[] = {
        config.cellSize, config.cellHeight, config.agentHeight, config.agentRadius,
        config.agentMaxClimb, config.agentMaxSlope, config.maxEdgeLen,
        config.maxSimplificationError, config.detailSampleDist,
        config.detailSampleMaxError
    };
    for (float value : configValues) {
        if (!std::isfinite(value)) {
            std::cerr << "[Pathfinder] Configuration contains a non-finite value" << std::endl;
            return false;
        }
    }
    if (config.cellSize <= 0.f || config.cellHeight <= 0.f ||
        config.agentHeight <= 0.f || config.agentRadius < 0.f ||
        config.agentMaxClimb < 0.f || config.agentMaxSlope < 0.f ||
        config.agentMaxSlope > 90.f || config.maxEdgeLen < 0.f ||
        config.maxSimplificationError < 0.f || config.detailSampleDist < 0.f ||
        config.detailSampleMaxError < 0.f || config.minRegionArea < 0 ||
        config.mergeRegionArea < 0 || config.maxVertsPerPoly < 3 ||
        config.maxVertsPerPoly > DT_VERTS_PER_POLYGON) {
        std::cerr << "[Pathfinder] Configuration contains an invalid range" << std::endl;
        return false;
    }
    const float intMax = static_cast<float>(std::numeric_limits<int>::max());
    if (config.agentHeight / config.cellHeight > intMax ||
        config.agentMaxClimb / config.cellHeight > intMax ||
        config.agentRadius / config.cellSize > intMax ||
        config.maxEdgeLen / config.cellSize > intMax) {
        std::cerr << "[Pathfinder] Configuration produces an out-of-range grid value" << std::endl;
        return false;
    }

    if (m_impl->filter) { delete m_impl->filter; m_impl->filter = nullptr; }
    if (m_impl->navQuery) { dtFreeNavMeshQuery(m_impl->navQuery); m_impl->navQuery = nullptr; }
    if (m_impl->navMesh) { dtFreeNavMesh(m_impl->navMesh); m_impl->navMesh = nullptr; }
    m_initialized = false;
    m_impl->blocks.clear();
    m_impl->keepBlocks = false;

    m_impl->config = config;

    m_impl->navMesh = dtAllocNavMesh();
    if (!m_impl->navMesh) {
        std::cerr << "[Pathfinder] Failed to allocate navmesh" << std::endl;
        return false;
    }

    dtNavMeshParams params;
    // Centrer l'origine pour que les coordonnees negatives ET positives tombent dans la tuile (0, 0)
    params.orig[0] = -50000.0f; params.orig[1] = -50000.0f; params.orig[2] = -50000.0f;
    // CORRECTION : tiles assez grandes pour coordonn�es en pixels
    params.tileWidth  = 100000.0f;
    params.tileHeight = 100000.0f;
    // Detour 32-bit dtPolyRef exige tileBits + polyBits <= 22 (saltBits >= 10).
    // 64 (6 bits) + 16384 (14 bits) = 20 bits -> saltBits = 12 (OK !)
    params.maxTiles   = 64;
    params.maxPolys   = 16384;

    dtStatus initStatus = m_impl->navMesh->init(&params);
    if (dtStatusFailed(initStatus)) {
        std::cerr << "[Pathfinder] Failed to init navmesh (dtStatus=0x"
                  << std::hex << initStatus << std::dec << ")" << std::endl;
        return false;
    }

    m_impl->navQuery = dtAllocNavMeshQuery();
    if (!m_impl->navQuery) {
        std::cerr << "[Pathfinder] Failed to allocate nav query" << std::endl;
        return false;
    }

    if (dtStatusFailed(m_impl->navQuery->init(m_impl->navMesh, 4096))) {
        std::cerr << "[Pathfinder] Failed to init nav query" << std::endl;
        return false;
    }

    m_impl->filter = new dtQueryFilter();
    m_impl->filter->setIncludeFlags(0xffff);
    m_impl->filter->setExcludeFlags(0);
    for (int i = 0; i < DT_MAX_AREAS; ++i)
        m_impl->filter->setAreaCost(i, 1.0f);

    m_initialized = true;
    std::cout << "[Pathfinder] Initialized" << std::endl;
    return true;
}

void Pathfinder::setOffset(const sf::Vector2f& offset) { m_offset = offset; }

void Pathfinder::setFilter(FilterType type) {
    if (!m_impl->filter) return;
    switch (type) {
        case FilterType::Walkable:
            m_impl->filter->setIncludeFlags(0xffff);
            m_impl->filter->setExcludeFlags(0);
            break;
        case FilterType::AvoidEnemies:
            m_impl->filter->setIncludeFlags(0xffff);
            m_impl->filter->setExcludeFlags(0x0001);
            break;
        case FilterType::PreferGround:
            for (int i = 0; i < DT_MAX_AREAS; ++i)
                m_impl->filter->setAreaCost(i, i == 0 ? 1.0f : 2.0f);
            break;
        default: break;
    }
}

bool Pathfinder::buildFromGeometry(const std::vector<sf::Vector3f>& vertices,
                                    const std::vector<int>& triangles) {
    if (!m_initialized) {
        std::cerr << "[Pathfinder] Not initialized" << std::endl;
        return false;
    }
    if (vertices.empty() || triangles.empty()) {
        std::cerr << "[Pathfinder] No vertices or triangles" << std::endl;
        return false;
    }
    if (triangles.size() % 3 != 0) {
        std::cerr << "[Pathfinder] Triangle index count must be divisible by three" << std::endl;
        return false;
    }
    for (const auto& vertex : vertices) {
        if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) ||
            !std::isfinite(vertex.z)) {
            std::cerr << "[Pathfinder] Geometry contains a non-finite vertex" << std::endl;
            return false;
        }
    }
    for (int index : triangles) {
        if (index < 0 || static_cast<size_t>(index) >= vertices.size()) {
            std::cerr << "[Pathfinder] Triangle index is outside the vertex array" << std::endl;
            return false;
        }
    }

    if (!m_impl->isRebuilding && !m_impl->keepBlocks) m_impl->blocks.clear();
    m_impl->keepBlocks = false;

    if (!m_impl->isRebuilding) {
        m_impl->baseVertices = vertices;
        m_impl->baseTriangles = triangles;
        m_impl->obstaclesDirty = false;
    }

    if (!m_impl->isRebuilding) std::cout << "[Pathfinder] Building navmesh: " << vertices.size()
              << " verts, " << triangles.size()/3 << " tris" << std::endl;

    float bmin[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    float bmax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};

    for (const auto& v : vertices) {
        bmin[0] = std::min(bmin[0], v.x); bmin[1] = std::min(bmin[1], v.y); bmin[2] = std::min(bmin[2], v.z);
        bmax[0] = std::max(bmax[0], v.x); bmax[1] = std::max(bmax[1], v.y); bmax[2] = std::max(bmax[2], v.z);
    }

    // CORRECTION CRITIQUE : la g�om�trie est plate (Y=0), forcer l'�tendue Y
    // sinon le heightfield a une hauteur nulle et aucun span n'est cr��
    bmax[1] = std::max(bmax[1], bmin[1] + m_impl->config.agentHeight * 2.0f + 1.0f);

    rcConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.cs = m_impl->config.cellSize;
    cfg.ch = m_impl->config.cellHeight;
    cfg.walkableSlopeAngle = m_impl->config.agentMaxSlope;
    cfg.walkableHeight = (int)ceilf(m_impl->config.agentHeight / cfg.ch);
    cfg.walkableClimb  = (int)floorf(m_impl->config.agentMaxClimb / cfg.ch);
    cfg.walkableRadius = (int)ceilf(m_impl->config.agentRadius / cfg.cs);
    cfg.maxEdgeLen     = (int)(m_impl->config.maxEdgeLen / cfg.cs);
    cfg.maxSimplificationError = m_impl->config.maxSimplificationError;
    cfg.minRegionArea  = (int)rcSqr(m_impl->config.minRegionArea);
    cfg.mergeRegionArea= (int)rcSqr(m_impl->config.mergeRegionArea);
    cfg.maxVertsPerPoly= m_impl->config.maxVertsPerPoly;
    cfg.detailSampleDist     = m_impl->config.detailSampleDist;
    cfg.detailSampleMaxError = m_impl->config.detailSampleMaxError;

    rcVcopy(cfg.bmin, bmin);
    rcVcopy(cfg.bmax, bmax);

    cfg.bmin[0] -= cfg.walkableRadius * cfg.cs;
    cfg.bmin[2] -= cfg.walkableRadius * cfg.cs;
    cfg.bmax[0] += cfg.walkableRadius * cfg.cs;
    cfg.bmax[2] += cfg.walkableRadius * cfg.cs;

    cfg.width      = (int)((cfg.bmax[0] - cfg.bmin[0]) / cfg.cs + 0.5f);
    cfg.height     = (int)((cfg.bmax[2] - cfg.bmin[2]) / cfg.cs + 0.5f);
    cfg.borderSize = cfg.walkableRadius + 3;

    if (!m_impl->isRebuilding) std::cout << "[Pathfinder] Grid: " << cfg.width << "x" << cfg.height
              << " cells, walkableH=" << cfg.walkableHeight
              << " walkableR=" << cfg.walkableRadius << std::endl;

    rcHeightfield* hf = rcAllocHeightfield();
    if (!hf || !rcCreateHeightfield(&m_impl->ctx, *hf, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) {
        rcFreeHeightField(hf);
        std::cerr << "[Pathfinder] Failed to create heightfield" << std::endl;
        return false;
    }

    std::vector<float> fv(vertices.size() * 3);
    for (size_t i = 0; i < vertices.size(); ++i) {
        fv[i*3+0] = vertices[i].x;
        fv[i*3+1] = vertices[i].y;
        fv[i*3+2] = vertices[i].z;
    }

    std::vector<unsigned char> triAreas(triangles.size() / 3, 0);
    rcMarkWalkableTriangles(&m_impl->ctx, cfg.walkableSlopeAngle,
                            fv.data(), (int)vertices.size(),
                            triangles.data(), (int)(triangles.size() / 3),
                            triAreas.data());

    if (!rcRasterizeTriangles(&m_impl->ctx, fv.data(), (int)vertices.size(),
                               triangles.data(), triAreas.data(),
                               (int)(triangles.size()/3), *hf, cfg.walkableClimb)) {
        rcFreeHeightField(hf);
        std::cerr << "[Pathfinder] Failed to rasterize" << std::endl;
        return false;
    }

    rcFilterLowHangingWalkableObstacles(&m_impl->ctx, cfg.walkableClimb, *hf);
    rcFilterLedgeSpans(&m_impl->ctx, cfg.walkableHeight, cfg.walkableClimb, *hf);
    rcFilterWalkableLowHeightSpans(&m_impl->ctx, cfg.walkableHeight, *hf);

    rcCompactHeightfield* chf = rcAllocCompactHeightfield();
    if (!chf || !rcBuildCompactHeightfield(&m_impl->ctx, cfg.walkableHeight, cfg.walkableClimb, *hf, *chf)) {
        rcFreeHeightField(hf); rcFreeCompactHeightfield(chf);
        std::cerr << "[Pathfinder] Failed compact heightfield" << std::endl;
        return false;
    }
    rcFreeHeightField(hf);

    // Marquer le volume PLEIN de chaque obstacle actif comme RC_NULL_AREA (totalement infranchissable)
    for (const auto& obs : m_impl->obstacles) {
        if (!obs.active) continue;
        float obmin[3], obmax[3];
        if (obs.radius > 0.f) {
            float r = obs.radius;
            obmin[0] = obs.bounds.position.x - r;
            obmin[1] = cfg.bmin[1] - 1.0f;
            obmin[2] = obs.bounds.position.y - r;
            obmax[0] = obs.bounds.position.x + r;
            obmax[1] = cfg.bmax[1] + 1.0f;
            obmax[2] = obs.bounds.position.y + r;
        } else if (obs.bounds.size.x > 0.f && obs.bounds.size.y > 0.f) {
            obmin[0] = obs.bounds.position.x;
            obmin[1] = cfg.bmin[1] - 1.0f;
            obmin[2] = obs.bounds.position.y;
            obmax[0] = obs.bounds.position.x + obs.bounds.size.x;
            obmax[1] = cfg.bmax[1] + 1.0f;
            obmax[2] = obs.bounds.position.y + obs.bounds.size.y;
        } else {
            continue;
        }
        rcMarkBoxArea(&m_impl->ctx, obmin, obmax, RC_NULL_AREA, *chf);
    }

    for (const auto& block : m_impl->blocks) {
        if (!block.enabled || block.isTrigger) continue;
        const float ymin = cfg.bmin[1] - 1.f;
        const float ymax = cfg.bmax[1] + 1.f;
        if (block.shape == CollisionShape::Box) {
            const float bmin[3] = {block.bounds.position.x, ymin, block.bounds.position.y};
            const float bmax[3] = {block.bounds.position.x + block.bounds.size.x, ymax,
                                   block.bounds.position.y + block.bounds.size.y};
            rcMarkBoxArea(&m_impl->ctx, bmin, bmax, RC_NULL_AREA, *chf);
        } else if (block.shape == CollisionShape::Circle && block.radius > 0.f) {
            const float center[3] = {block.center.x, ymin, block.center.y};
            rcMarkCylinderArea(&m_impl->ctx, center, block.radius, ymax - ymin, RC_NULL_AREA, *chf);
        } else if (block.shape == CollisionShape::Polygon && block.points.size() >= 3) {
            float signedArea = 0.f;
            float turn = 0.f;
            bool convex = true;
            for (size_t i = 0; i < block.points.size(); ++i) {
                const auto& a = block.points[i];
                const auto& b = block.points[(i + 1) % block.points.size()];
                const auto& c = block.points[(i + 2) % block.points.size()];
                signedArea += a.x * b.y - b.x * a.y;
                const float cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
                if (std::abs(cross) < 1e-6f) continue;
                if (turn == 0.f) turn = cross;
                else if ((cross > 0.f) != (turn > 0.f)) convex = false;
            }
            if (!convex || std::abs(signedArea) <= 1e-6f) {
                rcFreeCompactHeightfield(chf);
                std::cerr << "[Pathfinder] buildFromMaps: polygon blocker must be convex and non-degenerate"
                          << std::endl;
                return false;
            }
            std::vector<float> vertices3D;
            vertices3D.reserve(block.points.size() * 3);
            for (const auto& point : block.points) {
                vertices3D.push_back(point.x);
                vertices3D.push_back(0.f);
                vertices3D.push_back(point.y);
            }
            rcMarkConvexPolyArea(&m_impl->ctx, vertices3D.data(),
                                 static_cast<int>(block.points.size()), ymin, ymax,
                                 RC_NULL_AREA, *chf);
        }
    }

    if (!rcErodeWalkableArea(&m_impl->ctx, cfg.walkableRadius, *chf)) {
        rcFreeCompactHeightfield(chf);
        std::cerr << "[Pathfinder] Failed erode" << std::endl;
        return false;
    }
    if (!rcBuildDistanceField(&m_impl->ctx, *chf)) {
        rcFreeCompactHeightfield(chf);
        std::cerr << "[Pathfinder] Failed distance field" << std::endl;
        return false;
    }
    if (!rcBuildRegions(&m_impl->ctx, *chf, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea)) {
        rcFreeCompactHeightfield(chf);
        std::cerr << "[Pathfinder] Failed regions" << std::endl;
        return false;
    }

    rcContourSet* cset = rcAllocContourSet();
    if (!cset || !rcBuildContours(&m_impl->ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset)) {
        rcFreeCompactHeightfield(chf); rcFreeContourSet(cset);
        std::cerr << "[Pathfinder] Failed contours" << std::endl;
        return false;
    }

    rcPolyMesh* pmesh = rcAllocPolyMesh();
    if (!pmesh || !rcBuildPolyMesh(&m_impl->ctx, *cset, cfg.maxVertsPerPoly, *pmesh)) {
        rcFreeCompactHeightfield(chf); rcFreeContourSet(cset); rcFreePolyMesh(pmesh);
        std::cerr << "[Pathfinder] Failed poly mesh" << std::endl;
        return false;
    }
    rcFreeContourSet(cset);

    rcPolyMeshDetail* dmesh = rcAllocPolyMeshDetail();
    if (!dmesh || !rcBuildPolyMeshDetail(&m_impl->ctx, *pmesh, *chf,
                                          cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh)) {
        rcFreeCompactHeightfield(chf); rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);
        std::cerr << "[Pathfinder] Failed detail mesh" << std::endl;
        return false;
    }
    rcFreeCompactHeightfield(chf);

    // Marquer tous les polygones comme walkables
    for (int i = 0; i < pmesh->npolys; ++i) {
        pmesh->flags[i] = 1;
    }

    if (!m_impl->isRebuilding) std::cout << "[Pathfinder] PolyMesh: " << pmesh->nverts << " verts, "
              << pmesh->npolys << " polygons, Detail: " << dmesh->nverts
              << " verts, " << dmesh->ntris << " tris" << std::endl;
    if (pmesh->npolys == 0) {
        rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);
        std::cerr << "[Pathfinder] ERREUR: 0 polygone genere (verifier l'orientation des triangles ou cellSize/minRegionArea)." << std::endl;
        return false;
    }

    dtNavMeshCreateParams cp;
    memset(&cp, 0, sizeof(cp));
    cp.verts = pmesh->verts; cp.vertCount = pmesh->nverts;
    cp.polys = pmesh->polys; cp.polyAreas = pmesh->areas;
    cp.polyFlags = pmesh->flags; cp.polyCount = pmesh->npolys;
    cp.nvp = pmesh->nvp;
    cp.detailMeshes = dmesh->meshes; cp.detailVerts = dmesh->verts;
    cp.detailVertsCount = dmesh->nverts; cp.detailTris = dmesh->tris;
    cp.detailTriCount = dmesh->ntris;
    cp.walkableHeight = m_impl->config.agentHeight;
    cp.walkableRadius = m_impl->config.agentRadius;
    cp.walkableClimb  = m_impl->config.agentMaxClimb;
    cp.cs = cfg.cs; cp.ch = cfg.ch;
    cp.buildBvTree = true;
    rcVcopy(cp.bmin, pmesh->bmin);
    rcVcopy(cp.bmax, pmesh->bmax);

    unsigned char* tileData = nullptr;
    int tileDataSize = 0;

    if (!dtCreateNavMeshData(&cp, &tileData, &tileDataSize)) {
        rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);
        std::cerr << "[Pathfinder] Failed to create tile data" << std::endl;
        return false;
    }

    // Reconstruire proprement le navMesh avec orig = pmesh->bmin pour que la tuile (0, 0)
    // couvre exactement toute la geometrie (coordonnees negatives et positives incluses).
    dtFreeNavMesh(m_impl->navMesh);
    m_impl->navMesh = dtAllocNavMesh();
    if (!m_impl->navMesh) {
        dtFree(tileData);
        rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);
        std::cerr << "[Pathfinder] Failed to re-allocate navmesh" << std::endl;
        return false;
    }
    dtNavMeshParams rebuildParams;
    rebuildParams.orig[0] = pmesh->bmin[0];
    rebuildParams.orig[1] = pmesh->bmin[1];
    rebuildParams.orig[2] = pmesh->bmin[2];
    rebuildParams.tileWidth  = std::max(1000.0f, (pmesh->bmax[0] - pmesh->bmin[0]) * 2.0f + 100.0f);
    rebuildParams.tileHeight = std::max(1000.0f, (pmesh->bmax[2] - pmesh->bmin[2]) * 2.0f + 100.0f);
    rebuildParams.maxTiles   = 64;
    rebuildParams.maxPolys   = 16384;
    dtStatus reInitSt = m_impl->navMesh->init(&rebuildParams);
    if (dtStatusFailed(reInitSt)) {
        dtFree(tileData);
        rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);
        std::cerr << "[Pathfinder] Failed to re-init navmesh (dtStatus=0x"
                  << std::hex << reInitSt << std::dec << ")" << std::endl;
        return false;
    }
    m_impl->navQuery->init(m_impl->navMesh, 4096);

    dtStatus status = m_impl->navMesh->addTile(tileData, tileDataSize, DT_TILE_FREE_DATA, 0, nullptr);
    rcFreePolyMesh(pmesh); rcFreePolyMeshDetail(dmesh);

    if (dtStatusFailed(status)) {
        dtFree(tileData);
        std::cerr << "[Pathfinder] Failed to add tile (dtStatus=0x"
                  << std::hex << status << std::dec << ")" << std::endl;
        return false;
    }

    if (!m_impl->isRebuilding) std::cout << "[Pathfinder] Navmesh built successfully!" << std::endl;
    return true;
}

bool Pathfinder::buildFromMap(const MapLoader& map) {
    return buildFromMaps({&map});
}

bool Pathfinder::buildFromMaps(const std::vector<const MapLoader*>& maps) {
    std::vector<sf::Vector3f> vertices;
    std::vector<int> triangles;
    std::vector<CollisionData> blocks;

    for (const MapLoader* map : maps) {
        if (!map || !map->isLoaded()) continue;
        const sf::Vector2f size = map->getMapSize();
        if (size.x <= 0.f || size.y <= 0.f) continue;

        const sf::Vector2f corners[] = {
            map->toWorld({0.f, 0.f}), map->toWorld({size.x, 0.f}),
            map->toWorld(size), map->toWorld({0.f, size.y})
        };
        const int base = static_cast<int>(vertices.size());
        for (const auto& point : corners) vertices.push_back({point.x, 0.f, point.y});
        const bool mirrored = map->getScale().x * map->getScale().y < 0.f;
        const int normalWinding[] = {0, 2, 1, 0, 3, 2};
        const int mirroredWinding[] = {0, 1, 2, 0, 2, 3};
        for (int index = 0; index < 6; ++index) {
            triangles.push_back(base + (mirrored ? mirroredWinding[index] : normalWinding[index]));
        }

        for (const auto& collision : map->getCollisions()) {
            if (!collision.enabled || collision.isTrigger) continue;
            blocks.push_back(map->toWorldCollision(collision));
        }
    }

    if (vertices.empty()) {
        std::cerr << "[Pathfinder] buildFromMaps: no loaded maps" << std::endl;
        return false;
    }
    m_offset = {0.f, 0.f};
    m_impl->blocks = std::move(blocks);
    m_impl->keepBlocks = true;
    return buildFromGeometry(vertices, triangles);
}

PathResult Pathfinder::findPath(const sf::Vector2f& start, const sf::Vector2f& end) {
    return findPath3D({start.x, 0, start.y}, {end.x, 0, end.y});
}

PathResult Pathfinder::findPath3D(const sf::Vector3f& start, const sf::Vector3f& end) {
    PathResult result;

    if (m_impl->obstaclesDirty) updateObstacles(0.f);
    if (!m_initialized || !m_impl->navMesh || !m_impl->navQuery) {
        result.error = "Pathfinder not initialized";
        return result;
    }

    sf::Vector3f s = start, e = end;
    s.x -= m_offset.x; s.z -= m_offset.y;
    e.x -= m_offset.x; e.z -= m_offset.y;

    float startPos[3], endPos[3];
    m_impl->toRecastPos(s, startPos);
    m_impl->toRecastPos(e, endPos);

    // Rayon de recherche large pour compenser les impr�cisions
    float halfExtents[3] = {
        m_impl->config.agentRadius * 4.0f,
        m_impl->config.agentHeight * 2.0f,
        m_impl->config.agentRadius * 4.0f
    };

    dtPolyRef startRef = 0, endRef = 0;
    float startNearest[3], endNearest[3];

    m_impl->navQuery->findNearestPoly(startPos, halfExtents, m_impl->filter, &startRef, startNearest);
    m_impl->navQuery->findNearestPoly(endPos,   halfExtents, m_impl->filter, &endRef,   endNearest);

    if (!startRef) {
        std::cerr << "[Pathfinder] No start polygon near (" << startPos[0] << ", " << startPos[1] << ", " << startPos[2] << ")" << std::endl;
        result.error = "No start polygon";
        return result;
    }
    if (!endRef) {
        std::cerr << "[Pathfinder] No end polygon near (" << endPos[0] << ", " << endPos[1] << ", " << endPos[2] << ")" << std::endl;
        result.error = "No end polygon";
        return result;
    }

    dtPolyRef path[512];
    int pathCount = 0;

    dtStatus status = m_impl->navQuery->findPath(startRef, endRef, startNearest, endNearest,
                                                  m_impl->filter, path, &pathCount, 512);
    if (dtStatusFailed(status) || pathCount == 0) {
        result.error = "No path found";
        return result;
    }

    float straightPath[512 * 3];
    unsigned char straightPathFlags[512];
    dtPolyRef straightPathRefs[512];
    int straightPathCount = 0;

    status = m_impl->navQuery->findStraightPath(startNearest, endNearest, path, pathCount,
                                                 straightPath, straightPathFlags, straightPathRefs,
                                                 &straightPathCount, 512);
    if (dtStatusFailed(status) || straightPathCount == 0) {
        result.error = "Failed straight path";
        return result;
    }

    for (int i = 0; i < straightPathCount; ++i) {
        sf::Vector3f pt = m_impl->fromRecastPos3D(&straightPath[i * 3]);
        pt.x += m_offset.x; pt.z += m_offset.y;
        result.points3D.push_back(pt);
        result.points.push_back({pt.x, pt.z});
        if (i > 0) {
            auto& prev = result.points3D[i-1];
            result.totalDistance += std::hypot(pt.x - prev.x, pt.z - prev.z);
        }
    }

    // On conserve les points exacts de Detour (garantis sans collision avec les murs).

    result.success = true;
    if (m_impl->debugEnabled) m_impl->debugPath = result.points;
    return result;
}

Pathfinder::RaycastHit Pathfinder::raycast(const sf::Vector2f& start, const sf::Vector2f& end) {
    return raycast3D({start.x, 0, start.y}, {end.x, 0, end.y});
}

Pathfinder::RaycastHit Pathfinder::raycast3D(const sf::Vector3f& start, const sf::Vector3f& end) {
    RaycastHit hit;
    if (m_impl->obstaclesDirty) updateObstacles(0.f);
    if (!m_initialized || !m_impl->navQuery) return hit;

    sf::Vector3f s = start, e = end;
    s.x -= m_offset.x; s.z -= m_offset.y;
    e.x -= m_offset.x; e.z -= m_offset.y;

    float startPos[3], endPos[3];
    m_impl->toRecastPos(s, startPos);
    m_impl->toRecastPos(e, endPos);

    float halfExtents[3] = { m_impl->config.agentRadius*2, m_impl->config.agentHeight, m_impl->config.agentRadius*2 };
    dtPolyRef startRef = 0; float startNearest[3];
    m_impl->navQuery->findNearestPoly(startPos, halfExtents, m_impl->filter, &startRef, startNearest);
    if (!startRef) return hit;

    dtRaycastHit rayHit; rayHit.path = nullptr; rayHit.maxPath = 0;
    dtStatus status = m_impl->navQuery->raycast(startRef, startNearest, endPos, m_impl->filter, 0, &rayHit);

    if (dtStatusSucceed(status) && rayHit.t < 1.0f) {
        hit.hit = true; hit.distance = rayHit.t;
        float hp[3];
        for (int i = 0; i < 3; ++i) hp[i] = startNearest[i] + (endPos[i]-startNearest[i]) * rayHit.t;
        hit.position = m_impl->fromRecastPos3D(hp);
        hit.position.x += m_offset.x; hit.position.z += m_offset.y;
        hit.normal = {rayHit.hitNormal[0], rayHit.hitNormal[1], rayHit.hitNormal[2]};
        hit.hitEdgeIndex = rayHit.hitEdgeIndex;
    }
    return hit;
}

sf::Vector2f Pathfinder::findNearestPoint(const sf::Vector2f& point) {
    auto r = findNearestPoint3D({point.x, 0, point.y});
    return {r.x, r.z};
}

sf::Vector3f Pathfinder::findNearestPoint3D(const sf::Vector3f& point) {
    if (m_impl->obstaclesDirty) updateObstacles(0.f);
    if (!m_initialized || !m_impl->navQuery) return point;
    sf::Vector3f p = point; p.x -= m_offset.x; p.z -= m_offset.y;
    float pos[3] = {p.x, p.y, p.z};
    dtPolyRef ref = 0; float nearest[3];
    // Recherche progressive : si le point est au centre d'un gros obstacle, elargir le rayon
    const float scales[] = {2.f, 6.f, 16.f};
    for (float sc : scales) {
        float halfExtents[3] = {
            std::max(1.5f, m_impl->config.agentRadius * sc),
            m_impl->config.agentHeight * 2.f,
            std::max(1.5f, m_impl->config.agentRadius * sc)
        };
        dtStatus st = m_impl->navQuery->findNearestPoly(pos, halfExtents, m_impl->filter, &ref, nearest);
        if (dtStatusSucceed(st) && ref) {
            return {nearest[0] + m_offset.x, nearest[1], nearest[2] + m_offset.y};
        }
    }
    return point;
}

bool Pathfinder::isWalkable(const sf::Vector2f& point) {
    if (m_impl->obstaclesDirty) updateObstacles(0.f);
    if (!m_initialized || !m_impl->navQuery) return false;
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) return false;
    sf::Vector3f p{point.x - m_offset.x, 0.f, point.y - m_offset.y};
    float pos[3] = {p.x, p.y, p.z};
    float tol = std::max(0.25f, m_impl->config.cellSize);
    float halfExtents[3] = { tol, m_impl->config.agentHeight * 0.5f, tol };
    dtPolyRef ref = 0;
    float nearest[3];
    dtStatus st = m_impl->navQuery->findNearestPoly(pos, halfExtents, m_impl->filter, &ref, nearest);
    if (dtStatusFailed(st) || !ref) return false;
    return std::hypot(nearest[0] - pos[0], nearest[2] - pos[2]) < tol;
}

float Pathfinder::getHeightAt(const sf::Vector2f& point) {
    return findNearestPoint3D({point.x, 0, point.y}).y;
}

void Pathfinder::addObstacle(const DynamicObstacle& o) {
    removeObstacle(o.name);
    m_impl->obstacles.push_back(o);
    m_impl->obstaclesDirty = true;
}

void Pathfinder::removeObstacle(const std::string& name) {
    auto it = std::remove_if(m_impl->obstacles.begin(), m_impl->obstacles.end(),
        [&name](const DynamicObstacle& o){ return o.name == name; });
    if (it != m_impl->obstacles.end()) {
        m_impl->obstacles.erase(it, m_impl->obstacles.end());
        m_impl->obstaclesDirty = true;
    }
}

void Pathfinder::clearObstacles() {
    if (!m_impl->obstacles.empty()) {
        m_impl->obstacles.clear();
        m_impl->obstaclesDirty = true;
    }
}

void Pathfinder::updateObstacles(float dt) {
    (void)dt;
    if (!m_impl->obstaclesDirty || !m_initialized) return;
    if (m_impl->baseVertices.empty() || m_impl->baseTriangles.empty()) return;

    m_impl->obstaclesDirty = false;
    m_impl->isRebuilding = true;
    buildFromGeometry(m_impl->baseVertices, m_impl->baseTriangles);
    m_impl->isRebuilding = false;
}

void Pathfinder::renderDebug(sf::RenderWindow& window) {
    if (!m_impl->debugEnabled || m_impl->debugPath.empty()) return;
    for (size_t i = 1; i < m_impl->debugPath.size(); ++i) {
        sf::Vertex line[] = {
            sf::Vertex{m_impl->debugPath[i-1], m_impl->debugColor},
            sf::Vertex{m_impl->debugPath[i], m_impl->debugColor}
        };
        window.draw(line, 2, sf::PrimitiveType::Lines);
    }
    for (const auto& p : m_impl->debugPath) {
        sf::CircleShape pt(4); pt.setOrigin({4,4}); pt.setPosition(p);
        pt.setFillColor(m_impl->debugColor); window.draw(pt);
    }
}

void Pathfinder::setDebugEnabled(bool e) { m_impl->debugEnabled = e; }
void Pathfinder::setDebugColor(const sf::Color& c) { m_impl->debugColor = c; }
float Pathfinder::getAgentRadius() const { return m_impl->config.agentRadius; }
float Pathfinder::getAgentHeight() const { return m_impl->config.agentHeight; }

} // namespace win