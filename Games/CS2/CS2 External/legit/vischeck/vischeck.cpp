#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#include "vischeck.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <iostream>

namespace vischeck {

constexpr size_t LEAF_THRESHOLD = 32;

VisCheck::VisCheck(const std::string& optimizedGeometryFile) {
    Load(optimizedGeometryFile);
}

bool VisCheck::Load(const std::string& optimizedGeometryFile) {
    Clear();
    if (!geometry.LoadFromFile(optimizedGeometryFile)) {
        return false;
    }
    bvhNodes.reserve(geometry.meshes.size());
    for (auto& mesh : geometry.meshes) {
        if (!mesh.empty()) {
            bvhNodes.push_back(BuildBVH(mesh, 0, mesh.size()));
        }
    }
    return !bvhNodes.empty();
}

void VisCheck::Clear() {
    bvhNodes.clear();
    geometry.meshes.clear();
}

std::unique_ptr<BVHNode> VisCheck::BuildBVH(std::vector<TriangleCombined>& tris, size_t start, size_t end) {
    auto node = std::make_unique<BVHNode>();
    size_t count = end - start;
    if (count == 0) return node;

    AABB bounds = tris[start].ComputeAABB();
    for (size_t i = start + 1; i < end; ++i) {
        AABB triAABB = tris[i].ComputeAABB();
        bounds.min.x = (std::min)(bounds.min.x, triAABB.min.x);
        bounds.min.y = (std::min)(bounds.min.y, triAABB.min.y);
        bounds.min.z = (std::min)(bounds.min.z, triAABB.min.z);
        bounds.max.x = (std::max)(bounds.max.x, triAABB.max.x);
        bounds.max.y = (std::max)(bounds.max.y, triAABB.max.y);
        bounds.max.z = (std::max)(bounds.max.z, triAABB.max.z);
    }
    node->bounds = bounds;

    if (count <= LEAF_THRESHOLD) {
        node->triangles.assign(tris.begin() + start, tris.begin() + end);
        return node;
    }

    // Split along longest axis using linear-time median partition (O(N))
    Vector3 diff = bounds.max - bounds.min;
    int axis = (diff.x > diff.y && diff.x > diff.z) ? 0 : ((diff.y > diff.z) ? 1 : 2);

    size_t mid = start + count / 2;
    std::nth_element(tris.begin() + start, tris.begin() + mid, tris.begin() + end,
        [axis](const TriangleCombined& a, const TriangleCombined& b) {
            float ca = (axis == 0) ? (a.v0.x + a.v1.x + a.v2.x) :
                       (axis == 1) ? (a.v0.y + a.v1.y + a.v2.y) :
                                     (a.v0.z + a.v1.z + a.v2.z);
            float cb = (axis == 0) ? (b.v0.x + b.v1.x + b.v2.x) :
                       (axis == 1) ? (b.v0.y + b.v1.y + b.v2.y) :
                                     (b.v0.z + b.v1.z + b.v2.z);
            return ca < cb;
        });

    node->left = BuildBVH(tris, start, mid);
    node->right = BuildBVH(tris, mid, end);

    return node;
}

bool VisCheck::IntersectBVH(const BVHNode* node, const Vector3& rayOrigin, const Vector3& rayDir,
                            float maxDistance, float& hitDistance,
                            const TriangleCombined** hitTriangle) {
    if (!node || !node->bounds.RayIntersects(rayOrigin, rayDir)) {
        return false;
    }

    bool hit = false;
    if (node->IsLeaf()) {
        for (const auto& tri : node->triangles) {
            float t;
            if (RayIntersectsTriangle(rayOrigin, rayDir, tri, t)) {
                if (t > 0.001f && t < maxDistance && t < hitDistance) {
                    hitDistance = t;
                    hit = true;
                    if (hitTriangle)
                        *hitTriangle = &tri;
                }
            }
        }
    }
    else {
        if (node->left) {
            hit |= IntersectBVH(node->left.get(), rayOrigin, rayDir, maxDistance, hitDistance, hitTriangle);
        }
        if (node->right) {
            hit |= IntersectBVH(node->right.get(), rayOrigin, rayDir, maxDistance, hitDistance, hitTriangle);
        }
    }
    return hit;
}

bool VisCheck::IsPointVisible(const Vector3& point1, const Vector3& point2) const {
    if (bvhNodes.empty()) {
        return true; // No map geometry loaded
    }

    if (!std::isfinite(point1.x) || !std::isfinite(point1.y) || !std::isfinite(point1.z) ||
        !std::isfinite(point2.x) || !std::isfinite(point2.y) || !std::isfinite(point2.z)) {
        return false;
    }

    Vector3 rayDir = { point2.x - point1.x, point2.y - point1.y, point2.z - point1.z };
    float distanceSq = rayDir.dot(rayDir);
    if (distanceSq < 1e-4f || !std::isfinite(distanceSq)) {
        return true;
    }

    float distance = std::sqrt(distanceSq);
    if (distance < 1e-4f || !std::isfinite(distance)) {
        return true;
    }
    rayDir = { rayDir.x / distance, rayDir.y / distance, rayDir.z / distance };

    float hitDistance = (std::numeric_limits<float>::max)();
    const float margin = (std::max)(6.0f, distance * 0.04f);
    for (const auto& bvhRoot : bvhNodes) {
        if (!bvhRoot) continue;
        if (IntersectBVH(bvhRoot.get(), point1, rayDir, distance, hitDistance)) {
            if (hitDistance < distance - margin && hitDistance > 2.0f) {
                return false;
            }
        }
    }
    return true;
}

bool VisCheck::RayIntersectsTriangle(const Vector3& rayOrigin, const Vector3& rayDir, const TriangleCombined& triangle, float& t) {
    constexpr float EPSILON = 1e-7f;

    Vector3 edge1 = triangle.v1 - triangle.v0;
    Vector3 edge2 = triangle.v2 - triangle.v0;
    Vector3 h = rayDir.cross(edge2);
    float a = edge1.dot(h);

    if (a > -EPSILON && a < EPSILON)
        return false;

    float f = 1.0f / a;
    Vector3 s = rayOrigin - triangle.v0;
    float u = f * s.dot(h);

    if (u < 0.0f || u > 1.0f)
        return false;

    Vector3 q = s.cross(edge1);
    float v = f * rayDir.dot(q);

    if (v < 0.0f || u + v > 1.0f)
        return false;

    t = f * edge2.dot(q);

    return (t > EPSILON);
}

bool VisCheck::Raycast(const Vector3& rayOrigin, const Vector3& rayDir, float maxDistance,
                       float& hitDistance, Vector3* hitNormal) const {
    if (bvhNodes.empty()) {
        return false;
    }

    if (!std::isfinite(rayOrigin.x) || !std::isfinite(rayOrigin.y) || !std::isfinite(rayOrigin.z) ||
        !std::isfinite(rayDir.x) || !std::isfinite(rayDir.y) || !std::isfinite(rayDir.z) ||
        !std::isfinite(maxDistance) || maxDistance <= 0.0f) {
        return false;
    }

    float dirLen = std::sqrt(rayDir.dot(rayDir));
    if (dirLen < 1e-6f || !std::isfinite(dirLen)) {
        return false;
    }

    Vector3 normalizedDir = { rayDir.x / dirLen, rayDir.y / dirLen, rayDir.z / dirLen };
    hitDistance = (std::numeric_limits<float>::max)();
    const TriangleCombined* hitTriangle = nullptr;

    for (const auto& bvhRoot : bvhNodes) {
        if (!bvhRoot) continue;
        IntersectBVH(bvhRoot.get(), rayOrigin, normalizedDir, maxDistance, hitDistance, &hitTriangle);
    }

    if (hitDistance >= maxDistance || hitDistance == (std::numeric_limits<float>::max)()) {
        return false;
    }

    if (hitNormal && hitTriangle) {
        Vector3 edge1 = hitTriangle->v1 - hitTriangle->v0;
        Vector3 edge2 = hitTriangle->v2 - hitTriangle->v0;
        Vector3 normal = edge1.cross(edge2);
        float normalLen = std::sqrt(normal.dot(normal));
        if (normalLen > 1e-6f) {
            *hitNormal = Vector3(normal.x / normalLen, normal.y / normalLen, normal.z / normalLen);
        } else {
            *hitNormal = Vector3(0.0f, 0.0f, 1.0f);
        }
    }

    return true;
}

} // namespace vischeck
