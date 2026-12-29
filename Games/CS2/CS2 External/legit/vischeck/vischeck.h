#pragma once

#include <memory>
#include <vector>
#include <string>
#include "vischeck_geometry.h"
#include "vischeck_math.h"

namespace vischeck {

struct BVHNode {
    AABB bounds;
    std::unique_ptr<BVHNode> left;
    std::unique_ptr<BVHNode> right;
    std::vector<TriangleCombined> triangles;

    bool IsLeaf() const {
        return left == nullptr && right == nullptr;
    }
};

class VisCheck
{
public:
    VisCheck() = default;
    explicit VisCheck(const std::string& optimizedGeometryFile);

    bool Load(const std::string& optimizedGeometryFile);
    bool IsLoaded() const { return bvhRoot != nullptr; }
    void Clear();

    bool IsPointVisible(const Vector3& point1, const Vector3& point2) const;
    static bool RayIntersectsTriangle(const Vector3& rayOrigin, const Vector3& rayDir,
        const TriangleCombined& triangle, float& t);

    // General-purpose raycast against the loaded map geometry.
    // Returns true if the ray hits any triangle within maxDistance.
    // hitDistance is the distance along the ray to the closest impact.
    // If hitNormal is non-null, it receives the triangle normal at the impact.
    // If hitMesh is non-null, it receives the index of the geometry mesh that
    // produced the closest hit (-1 when nothing was hit).
    // skipMeshMask uses two bit ranges per mesh index i:
    //   bit i      => mesh i is skipped entirely (pure clip/skybox shell)
    //   bit 32 + i => mesh i is edge-filtered: only triangles whose longest
    //                 edge exceeds clipEdgeMin are ignored (mixed meshes
    //                 where clip faces share the mesh with real props).
    bool Raycast(const Vector3& rayOrigin, const Vector3& rayDir, float maxDistance,
                 float& hitDistance, Vector3* hitNormal = nullptr, int* hitMesh = nullptr,
                 unsigned long long skipMeshMask = 0, float clipEdgeMin = 0.0f) const;

private:
    OptimizedGeometry geometry;
    // Single BVH over ALL meshes (each tri carries its source mesh index),
    // so a closestHit costs one traversal instead of one per mesh.
    std::unique_ptr<BVHNode> bvhRoot;
    // Sorted quantized centroids of known clip-volume triangles (Ancient).
    // Only populated for maps that need it; empty = no per-tri filtering.
    std::vector<unsigned long long> clipTriKeys;

    static std::unique_ptr<BVHNode> BuildBVH(std::vector<TriangleCombined>& tris, size_t start, size_t end);
    // skipModes: per-mesh mode array indexed by TriangleCombined::mesh —
    //   0 = solid, 1 = skip whole mesh, 2 = edge-filter (skip tris whose
    //   longest edge exceeds edgeSqLimit, derived from clipEdgeMin).
    static bool IntersectBVH(const BVHNode* node, const Vector3& rayOrigin, const Vector3& rayDir,
                             float maxDistance, float& hitDistance,
                             const TriangleCombined** hitTriangle = nullptr,
                             const unsigned char* skipModes = nullptr,
                             float edgeSqLimit = 0.0f,
                             const std::vector<unsigned long long>* clipKeys = nullptr);
};

} // namespace vischeck
