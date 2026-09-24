enum Facing {
    FACING_NONE  = 0,
    FACING_RIGHT = 1,
    FACING_LEFT  = 2,
    FACING_FRONT = 4,
    FACING_BACK  = 8
};

static void wb_init(walkboxes_t* walkboxes, ng_room* room, ng_value_t array) {
    walkboxes->walkboxes_count = 0;

    ng_array_t* arr = ng_arr(array);
    for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
        ng_value_t dict = ng_arr_v(arr, i);

        ng_string_t polygon_str = ng_dict_str(ng_dict(dict), NG_STRING("polygon"));
        ng_string_t name_str = ng_dict_str(ng_dict(dict), NG_STRING("name"));
        ng_string_t facing_str = ng_dict_str(ng_dict(dict), NG_STRING("facing"));
        
        if (walkboxes->walkboxes_count >= MAX_WALKBOXES) {
            fprintf(stderr, "Room '%.*s' contains more than %d walkboxes.", room->key.size, room->key.data, MAX_WALKBOXES);
            break;
        }

        walkbox_t* new_box = &walkboxes->walkboxes[walkboxes->walkboxes_count];
        ng_polygon_t polygon;
        str_parse_poly(polygon_str, &polygon);

        if (!polygon.count) {
            fprintf(stderr, "Room '%.*s': Illegal or missing walkbox polygon.", room->key.size, room->key.data);
            continue;
        }

        if (polygon.count < 4) {
            fprintf(stderr, "Room '%.*s': Walkbox polygon is less than 4 points.", room->key.size, room->key.data);
            continue;
        }

        new_box->polygon = polygon;
        new_box->name = name_str;
        new_box->number = walkboxes->walkboxes_count++;

        if (facing_str.size) {
            uint32_t facing_flags = FACING_NONE;

            if (str_find(facing_str, 'F').found) {
                facing_flags |= FACING_FRONT;
            }
            if (str_find(facing_str, 'B').found) {
                facing_flags |= FACING_BACK;
            }
            if (str_find(facing_str, 'L').found) {
                facing_flags |= FACING_LEFT;
            }
            if (str_find(facing_str, 'R').found) {
                facing_flags |= FACING_RIGHT;
            }
            new_box->facing = facing_flags;
        }

        new_box->is_hole = false;
    }

    walkboxes->needs_glue_walkboxes = true;
    walkboxes->needs_build_graph    = true;
}

static ng_point_t wb_add_point_to_poly(walkboxes_t* this, ng_point_t p0, ng_point_t p1, ng_polygon_t* poly) {
    static const float longEdgeLength = 300.0f;

    float dx = p0.x - p1.x;
    float dy = p0.y - p1.y;
    float distSq = (dx * dx) + (dy * dy);

    float maxEdgeLen = longEdgeLength;
    float maxEdgeLenSq = maxEdgeLen * maxEdgeLen;

    // Subdivide the edge if it exceeds maxEdgeLen
    if (distSq > maxEdgeLenSq) {
        ng_point_t currentP0 = p0;

        while (true) {
            // Calculate midpoint between currentP0 and p1
            ng_point_t mid;
            mid.x = (currentP0.x + p1.x) * 0.5f;
            mid.y = (currentP0.y + p1.y) * 0.5f;

            // Recursively process first half: [currentP0 -> mid]
            wb_add_point_to_poly(this, currentP0, mid, poly);

            // Check if remaining segment [mid -> p1] is still too long
            float remDx = mid.x - p1.x;
            float remDy = mid.y - p1.y;
            float remDistSq = (remDx * remDx) + (remDy * remDy);

            if (remDistSq <= maxEdgeLenSq) {
                break;
            }

            currentP0 = mid;
        }
    }

    poly->points[poly->count++] = p1;

    return p1;
}

static void wb_to_polygon(walkboxes_t* this, PathC* contour, ng_polygon_t* polygon) {
    ng_point_t prevPt = { (float)path_get_x(contour, 0), (float)path_get_y(contour, 0) };
    for (size_t i = 0; i < path_size(contour); ++i) {
        ng_point_t nextPt = { (float)path_get_x(contour, i), (float)path_get_y(contour, i) };
        prevPt = wb_add_point_to_poly(this, prevPt, nextPt, polygon);
    }
}

static void wb_get_poly_lists(walkboxes_t* this, const PolyNodeC* polynode, joined_walk_polygon_t* parent, int32_t treeLevel) {
    joined_walk_polygon_t* currentParent = parent;

    PathC* contour = polynode_contour(polynode);
    if (!path_empty(contour)) {

        bool isHole = polynode_is_hole(polynode);

        if (treeLevel == 1) {
            if (isHole) {
                fprintf(stderr, "Hole in poly at top level, see Malc, this shouldnt happen!\n");
            }

            currentParent = &this->glued_walk_polys[this->glued_walk_polys_count++];
            wb_to_polygon(this, contour, &currentParent->polygon);
        } else {
            if (!isHole) {
                fprintf(stderr, "Non Hole in poly at a child level, see Malc, this shouldnt happen!\n");
            }

            if (currentParent) {
                wb_to_polygon(this, contour, &currentParent->holes[currentParent->holes_count++]);
            }
        }
    }

    int32_t childCount = polynode_child_count(polynode);
    for (int32_t i = 0; i < childCount; ++i) {
        PolyNodeC* childNode = polynode_child(polynode, i);
        wb_get_poly_lists(this, childNode, currentParent, treeLevel + 1);
    }
}

static void wb_build_glued_walkbox_and_paths(walkboxes_t* this) {
    ClipperC* clipper = clipper_create();

    for (uint32_t i = 0; i < this->walkboxes_count; ++i) {
        walkbox_t* walkbox = &this->walkboxes[i];
        if (walkbox->hidden)
            continue;

        ng_polygon_t* polygon = &walkbox->polygon;
        int pointCount = polygon->count;
        if (pointCount == 0)
            continue;

        IntPointC ppg[MAX_POLYGON_POINTS];
        ng_point_t p0 = polygon->points[0];
        ng_point_t p1 = polygon->points[1];
        ng_point_t p2 = polygon->points[2];

        float crossProduct = (p1.x - p0.x) * (p2.y - p1.y) - (p1.y - p0.y) * (p2.x - p1.x);

        if (crossProduct >= 0.0f) {
            // Reverse order
            for (int i = pointCount - 1, dstIdx = 0; i >= 0; --i, ++dstIdx) {
                ng_point_t pt = polygon->points[i];
                ppg[dstIdx] = (IntPointC){(int64_t)pt.x, (int64_t)pt.y};
            }
        } else {
            // Forward order
            for (int i = 0; i < pointCount; ++i) {
                ng_point_t pt = polygon->points[i];
                ppg[i] = (IntPointC){(int64_t)pt.x, (int64_t)pt.y};
            }
        }

        clipper_add_path(clipper, ppg, pointCount, PT_SUBJECT, true);
    }

    PolyTreeC* polyTree = polytree_create();
    clipper_execute(clipper, CLIPPER_UNION, polyTree, CLIPPER_POLY_FILL_NON_ZERO);

    this->glued_walk_polys_count = 0;

    wb_get_poly_lists(this, polyTree, 0, 0);

    clipper_destroy(clipper);
    polytree_destroy(polyTree);
}

static void wb_build_graph(walkboxes_t* this, uint8_t forceRebuild) {
    if (forceRebuild) {
        this->needs_glue_walkboxes = true;
        this->needs_build_graph = true;

        wb_build_glued_walkbox_and_paths(this);

        this->needs_glue_walkboxes = false;
        this->needs_build_graph = true;
    } 
    else {
        if (this->needs_glue_walkboxes) {
            wb_build_glued_walkbox_and_paths(this);

            this->needs_glue_walkboxes = false;
            this->needs_build_graph = true;
        } 
        else if (!this->needs_build_graph) {
            return;
        }
    }

    for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
        joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
        if (poly) {
            wb_build_graph(poly, forceRebuild);
        }
    }

    this->needs_build_graph = false;
}

// GGLineObject* wb_find_walk_path(walkboxes_t* this, ng_point_t start, ng_point_t end, uint32_t options) {
//     wb_build_graph(this, 0);

//     joined_walk_polygon_t* containingPoly = 0;

//     // check if start point is directly inside any polygon
//     for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
//         joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
//         if (polynode_is_in_polygon(poly, &start)) {
//             if (containingPoly) {
//                 fprintf(stderr, "Internal error! Somehow I am inside two glued walk polys at once?\n");
//             }
//             containingPoly = poly;
//         }
//     }

//     // If start point is inside a polygon, find path directly
//     if (containingPoly) {
//         return wb_find_walk_path(containingPoly, start, end, options, 0);
//     }

//     // Start point is outside; find the closest polygon to start
//     joined_walk_polygon_t* closestPoly = 0;
//     ng_point_t closestStartPt = { 0.0f, 0.0f };
//     float minDistanceSq = FLT_MAX;

//     for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
//         joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
//         ng_point_t projectedPt;
//         float distSq = wb_closest_point_inside_poly(&projectedPt, poly, start);

//         if (distSq < minDistanceSq) {
//             minDistanceSq = distSq;
//             closestStartPt = projectedPt;
//             closestPoly = poly;
//         }
//     }

//     // If no suitable polygon was found
//     if (!closestPoly) {
//         fprintf(stderr, "Unable to find a good start Pos\n");
//         return 0;
//     }

//     return wb_find_walk_path(closestPoly, closestStartPt, end, options, &start);
// }