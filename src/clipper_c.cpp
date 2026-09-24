#include <stddef.h>
#include "clipper_c.h"
#include "clipper.hpp"
#include <vector>

extern "C" {

ClipperC* clipper_create() {
    return reinterpret_cast<ClipperC*>(new ClipperLib::Clipper());
}

void clipper_destroy(ClipperC* clipper) {
    delete reinterpret_cast<ClipperLib::Clipper*>(clipper);
}

bool clipper_add_path(ClipperC* clipper, const IntPointC* points, size_t count, PolyTypeC poly_type, bool closed) {
    if (!clipper || !points) return false;

    auto* cpp_clipper = reinterpret_cast<ClipperLib::Clipper*>(clipper);
    
    ClipperLib::Path path;
    path.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        path.push_back(ClipperLib::IntPoint(points[i].x, points[i].y));
    }

    return cpp_clipper->AddPath(path, static_cast<ClipperLib::PolyType>(poly_type), closed);
}

PolyTreeC* polytree_create() {
    return reinterpret_cast<PolyTreeC*>(new ClipperLib::PolyTree());
}

void polytree_destroy(PolyTreeC* polytree) {
    delete reinterpret_cast<ClipperLib::PolyTree*>(polytree);
}

void polytree_clear(PolyTreeC* polytree) {
    if (polytree) {
        reinterpret_cast<ClipperLib::PolyTree*>(polytree)->Clear();
    }
}

bool clipper_execute(ClipperC* clipper, ClipTypeC clip_type, PolyTreeC* polytree, PolyFillTypeC fill_type) {
    if (!clipper || !polytree) return false;

    auto* cpp_clipper = reinterpret_cast<ClipperLib::Clipper*>(clipper);
    auto* cpp_polytree = reinterpret_cast<ClipperLib::PolyTree*>(polytree);

    return cpp_clipper->Execute(
        static_cast<ClipperLib::ClipType>(clip_type),
        *cpp_polytree,
        static_cast<ClipperLib::PolyFillType>(fill_type),
        static_cast<ClipperLib::PolyFillType>(fill_type)
    );
}

PathC* polynode_contour(PolyNodeC* polynode) {
    return reinterpret_cast<PathC*>(reinterpret_cast<ClipperLib::PolyNode*>(polynode)->Contour.data());
}

size_t path_size(PathC* path) {
    return reinterpret_cast<ClipperLib::Path*>(path)->size();
}

int64_t path_get_x(PathC* path, size_t index) {
    return reinterpret_cast<ClipperLib::Path*>(path)->at(index).X;
}

int64_t path_get_y(PathC* path, size_t index) {
    return reinterpret_cast<ClipperLib::Path*>(path)->at(index).Y;
}

bool path_empty(PathC* path) {
    return reinterpret_cast<ClipperLib::Path*>(path)->empty();
}

size_t polynode_child_count(PolyNodeC* polynode) {
    return reinterpret_cast<ClipperLib::PolyNode*>(polynode)->Childs.size();
}

PolyNodeC* polynode_child(PolyNodeC* polynode, size_t index) {
    return reinterpret_cast<PolyNodeC*>(reinterpret_cast<ClipperLib::PolyNode*>(polynode)->Childs.at(index));
}

bool polynode_is_hole(PolyNodeC* polynode) {
    return reinterpret_cast<ClipperLib::PolyNode*>(polynode)->IsHole();
}

bool polynode_is_in_polygon(PolyNodeC* polynode, const IntPointC* point) {
    return ClipperLib::PointInPolygon(
        ClipperLib::IntPoint(point->x, point->y),
        reinterpret_cast<ClipperLib::PolyNode*>(polynode)->Contour
    ) != 0;
}

}
