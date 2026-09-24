#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ClipperC ClipperC;
typedef struct PolyTreeC PolyTreeC;
typedef struct PolyNodeC PolyNodeC;
typedef struct PathC PathC;

typedef struct {
    int64_t x;
    int64_t y;
} IntPointC;

typedef enum {
    CLIPPER_INTERSECTION = 0,
    CLIPPER_UNION = 1,
    CLIPPER_DIFFERENCE = 2,
    CLIPPER_XOR = 3
} ClipTypeC;

typedef enum {
    CLIPPER_POLY_FILL_EVEN_ODD = 0,
    CLIPPER_POLY_FILL_NON_ZERO = 1
} PolyFillTypeC;

typedef enum { PT_SUBJECT = 0, PT_CLIP = 1 } PolyTypeC;

ClipperC* clipper_create(void);
void clipper_destroy(ClipperC* clipper);

bool clipper_add_path(ClipperC* clipper, const IntPointC* points, size_t count, PolyTypeC poly_type, bool closed);
bool clipper_execute(ClipperC* clipper, ClipTypeC clip_type, PolyTreeC* polytree, PolyFillTypeC fill_type);

// PolyTree
PolyTreeC* polytree_create(void);
void polytree_destroy(PolyTreeC* polytree);
void polytree_clear(PolyTreeC* polytree);

PathC* polynode_contour(PolyNodeC* polynode);
size_t polynode_child_count(PolyNodeC* polynode);
PolyNodeC* polynode_child(PolyNodeC* polynode, size_t index);
bool polynode_is_hole(PolyNodeC* polynode);
bool polynode_is_in_polygon(PolyNodeC* polynode, const IntPointC* point);

size_t path_size(PathC* path);
int64_t path_get_x(PathC* path, size_t index);
int64_t path_get_y(PathC* path, size_t index);
bool path_empty(PathC* path);

#ifdef __cplusplus
}
#endif