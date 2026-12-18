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
    bool IsLoaded() const { return !bvhNodes.empty(); }
    void Clear();

    bool IsPointVisible(const Vector3& point1, const Vector3& point2) const;
    static bool RayIntersectsTriangle(const Vector3& rayOrigin, const Vector3& rayDir,
        const TriangleCombined& triangle, float& t);

    // General-purpose raycast against the loaded map geometry.
    // Returns true if the ray hits any triangle within maxDistance.
    // hitDistance is the distance along the ray to the closest impact.
    // If hitNormal is non-null, it receives the triangle normal at the impact.
    bool Raycast(const Vector3& rayOrigin, const Vector3& rayDir, float maxDistance,
                 float& hitDistance, Vector3* hitNormal = nullptr) const;

private:
    OptimizedGeometry geometry;
    std::vector<std::unique_ptr<BVHNode>> bvhNodes;

    static std::unique_ptr<BVHNode> BuildBVH(std::vector<TriangleCombined>& tris, size_t start, size_t end);
    static bool IntersectBVH(const BVHNode* node, const Vector3& rayOrigin, const Vector3& rayDir,
                             float maxDistance, float& hitDistance,
                             const TriangleCombined** hitTriangle = nullptr);
};

} // namespace vischeck
