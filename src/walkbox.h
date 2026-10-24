#define MAX_OPEN_LIST 96
#define MAX_CLOSED_LIST 512

enum Facing {
    FACING_NONE  = 0,
    FACING_RIGHT = 1,
    FACING_LEFT  = 2,
    FACING_FRONT = 4,
    FACING_BACK  = 8
};

static ng_point_t wb_delta[0x18] =  {
    {-1,0},
    {1,0},
    {0,-1},
    {0,1},
    {-1,-1},
    {-1,1},
    {1,-1},
    {1,1},
    {-2,0},
    {2,0},
    {0,-2},
    {0,2},
    {-2,-1},
    {2,-1},
    {-2,1},
    {2,1},
    {-1,-2},
    {-1,2},
    {1,-2},
    {1,2},
    {-2,-2},
    {-2,2},
    {2,-2},
    {2,2},
};

static void wb_clear_glued(walkboxes_t* this) {
    for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
        free(this->glued_walk_polys[i].path_link_table);
        memset(&this->glued_walk_polys[i], 0, sizeof(joined_walk_polygon_t));
    }
    this->glued_walk_polys_count = 0;
}

static void wb_init(walkboxes_t* walkboxes, ng_room* room, ng_value_t array) {
    walkboxes->walkboxes_count = 0;
    if(array.type != NGNull) {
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

            NG_ASSERT(walkboxes->walkboxes_count < MAX_WALKBOXES);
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

            memset(new_box, 0, sizeof(*new_box));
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
    }

    walkboxes->needs_glue_walkboxes = true;
    walkboxes->needs_build_graph    = true;
}

static ng_point_t wb_add_point_to_poly(walkboxes_t* this, ng_point_t p0, ng_point_t p1, ng_polygon_t* poly) {
    float dx = p0.x - p1.x;
    float dy = p0.y - p1.y;
    float distSq = (dx * dx) + (dy * dy);

    float maxEdgeLen = state->wb_long_edge_length;
    float maxEdgeLenSq = maxEdgeLen * maxEdgeLen;

    if (distSq > maxEdgeLenSq) {
        ng_point_t currentP0 = p0;

        uint32_t iterationCount = 0;
        while (true) {
            iterationCount++;
            NG_ASSERT(iterationCount < 1000); // Prevent infinite loop
            ng_point_t mid;
            mid.x = (currentP0.x + p1.x) * 0.5f;
            mid.y = (currentP0.y + p1.y) * 0.5f;

            wb_add_point_to_poly(this, currentP0, mid, poly);

            float remDx = mid.x - p1.x;
            float remDy = mid.y - p1.y;
            float remDistSq = (remDx * remDx) + (remDy * remDy);

            if (remDistSq <= maxEdgeLenSq) {
                break;
            }

            currentP0 = mid;
        }
    }

    NG_ASSERT(poly->count < MAX_POLYGON_POINTS);
    poly->points[poly->count++] = p1;

    return p1;
}

static void wb_to_polygon(walkboxes_t* this, PathC* contour, ng_polygon_t* polygon) {
    polygon->count = 0;
    size_t size = path_size(contour);
    if(!size)
        return;
    ng_point_t prevPt = { (float)path_get_x(contour, 0), (float)path_get_y(contour, 0) };
    for (size_t i = 0; i < size; ++i) {
        ng_point_t nextPt = { (float)path_get_x(contour, i), (float)path_get_y(contour, i) };
        prevPt = wb_add_point_to_poly(this, prevPt, nextPt, polygon);
    }
}

static void wb_get_poly_lists(walkboxes_t* this, const PolyNodeC* polynode, joined_walk_polygon_t* parent, int32_t treeLevel) {
    joined_walk_polygon_t* currentParent = parent;

    PathC* contour = polynode_contour(polynode);
    if (contour && !path_empty(contour)) {

        bool isHole = polynode_is_hole(polynode);

        if (treeLevel == 1) {
            if (isHole) {
                fprintf(stderr, "Hole in poly at top level, see Malc, this shouldnt happen!\n");
            }

            NG_ASSERT(this->glued_walk_polys_count < 20);
            currentParent = &this->glued_walk_polys[this->glued_walk_polys_count++];
            currentParent->holes_count = 0;
            wb_to_polygon(this, contour, &currentParent->polygon);
        } else {
            if (!isHole) {
                fprintf(stderr, "Non Hole in poly at a child level, see Malc, this shouldnt happen!\n");
            }

            if (currentParent) {
                NG_ASSERT(currentParent->holes_count < 16);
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
        NG_ASSERT(i < MAX_WALKBOXES);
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
                NG_ASSERT(i < MAX_POLYGON_POINTS);
                ng_point_t pt = polygon->points[i];
                NG_ASSERT(dstIdx < MAX_POLYGON_POINTS);
                ppg[dstIdx] = (IntPointC){(int64_t)pt.x, (int64_t)pt.y};
            }
        } else {
            // Forward order
            for (int i = 0; i < pointCount; ++i) {
                NG_ASSERT(i < MAX_POLYGON_POINTS);
                ng_point_t pt = polygon->points[i];
                ppg[i] = (IntPointC){(int64_t)pt.x, (int64_t)pt.y};
            }
        }

        clipper_add_path(clipper, ppg, pointCount, PT_SUBJECT, true);
    }

    PolyTreeC* polyTree = polytree_create();
    clipper_execute(clipper, CLIPPER_UNION, polyTree, CLIPPER_POLY_FILL_NON_ZERO);

    wb_clear_glued(this);

    wb_get_poly_lists(this, polyTree, 0, 0);

    clipper_destroy(clipper);
    polytree_destroy(polyTree);
}

static ng_point_t wb_closest_point_to_line(ng_point_t p, ng_point_t p1, ng_point_t p2) {
    ng_point_t result;
    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    float wx = p.x - p1.x;
    float wy = p.y - p1.y;
    float segmentLengthSq = dx * dx + dy * dy;

    if (p1.x == p2.x && p1.y == p2.y) {
        result = p1;
    } else {
        float t = (wx * dx + wy * dy) / segmentLengthSq;
        if (t < 0.0f) {
            result = p1;
        } else if (t > 1.0f) {
            result = p2;
        } else {
            result.x = p1.x + t * dx;
            result.y = p1.y + t * dy;
        }
    }

    return result;
}

static ng_point_t wb_closest_point_to(joined_walk_polygon_t* poly, ng_point_t point, ng_point_t* intersectLineStart, ng_point_t* intersectLineEnd, float belowWeight, float aboveWeight) {
    ng_point_t result = point;

    ng_polygon_t* polyList[17];
    int polyListCount = 0;

    if (poly) {
        for (int i = 0; i < poly->holes_count; ++i) {
            NG_ASSERT(polyListCount < 17);
            polyList[polyListCount++] = &poly->holes[i];
        }

        if (poly->polygon.count) {
            NG_ASSERT(polyListCount < 17);
            polyList[polyListCount++] = &poly->polygon;
        }
    }

    float minBelowDist = FLT_MAX;
    float minAboveDist = FLT_MAX;

    ng_point_t bestBelowPoint = point;
    ng_point_t bestBelowSegStart = {0, 0};
    ng_point_t bestBelowSegEnd   = {0, 0};

    ng_point_t bestAbovePoint = point;
    ng_point_t bestAboveSegStart = {0, 0};
    ng_point_t bestAboveSegEnd   = {0, 0};

    for (int i = 0; i < polyListCount; ++i) {
        NG_ASSERT(i < 17);
        ng_polygon_t* polyObj = polyList[i];
        ng_point_t* pointsArr = polyObj->points;
        int32_t pointCount = polyObj->count;

        for (int32_t i = 0; i < pointCount; ++i) {
            int32_t nextIdx = (i == pointCount - 1) ? 0 : (i + 1);

            NG_ASSERT(i < MAX_POLYGON_POINTS);
            NG_ASSERT(nextIdx < MAX_POLYGON_POINTS);
            ng_point_t p1 = pointsArr[i];
            ng_point_t p2 = pointsArr[nextIdx];

            ng_point_t closestOnSeg = wb_closest_point_to_line(point, p1, p2);

            float dx = closestOnSeg.x - point.x;
            float dy = closestOnSeg.y - point.y;
            float dist = sqrtf(dx * dx + dy * dy);

            if (closestOnSeg.y >= point.y) {
                if (dist < minAboveDist) {
                    minAboveDist = dist;
                    bestAbovePoint    = closestOnSeg;
                    bestAboveSegStart = p1;
                    bestAboveSegEnd   = p2;
                }
            } else {
                if (dist < minBelowDist) {
                    minBelowDist = dist;
                    bestBelowPoint    = closestOnSeg;
                    bestBelowSegStart = p1;
                    bestBelowSegEnd   = p2;
                }
            }
        }
    }

    float weightedBelowDist = minBelowDist * belowWeight;
    float weightedAboveDist = minAboveDist * aboveWeight;

    if (weightedAboveDist <= weightedBelowDist) {
        if (intersectLineStart) *intersectLineStart = bestAboveSegStart;
        if (intersectLineEnd)   *intersectLineEnd   = bestAboveSegEnd;
        result = bestAbovePoint;
    } else {
        if (intersectLineStart) *intersectLineStart = bestBelowSegStart;
        if (intersectLineEnd)   *intersectLineEnd   = bestBelowSegEnd;
        result = bestBelowPoint;
    }

    return result;
}

static bool wb_is_in_polygon_complex(ng_polygon_t* poly, ng_point_t* point, bool toleranceOnOutside) {
    uint32_t numPoints = poly->count;
    if (numPoints == 0) {
        return false;
    }

    NG_ASSERT(numPoints < MAX_POLYGON_POINTS);
    ng_point_t pPrev = poly->points[poly->count - 1];
    float distPrevSq = (point->x - pPrev.x) * (point->x - pPrev.x) + (point->y - pPrev.y) * (point->y - pPrev.y);

    bool inside = false;
    for (size_t i = 0; i < numPoints; ++i) {
        NG_ASSERT(i < MAX_POLYGON_POINTS);
        ng_point_t pCurr = poly->points[i];

        float distCurrSq = (point->x - pCurr.x) * (point->x - pCurr.x) + (point->y - pCurr.y) * (point->y - pCurr.y);
        float edgeLenSq = (pCurr.x - pPrev.x) * (pCurr.x - pPrev.x) + (pCurr.y - pPrev.y) * (pCurr.y - pPrev.y);
        float distProductSqrt = sqrtf(distCurrSq * distPrevSq);
        float collinearityError = (2.0f * distProductSqrt) + distCurrSq + distPrevSq - edgeLenSq;

        if (collinearityError < 1e-10f) {
            return toleranceOnOutside;
        }

        ng_point_t pMin = (pCurr.x <= pPrev.x) ? pCurr : pPrev;
        ng_point_t pMax = (pCurr.x <= pPrev.x) ? pPrev : pCurr;

        if (point->x > pMin.x && point->x <= pMax.x) {
            float crossProduct = (point->x - pMin.x) * (pMax.y - pMin.y) - (point->y - pMin.y) * (pMax.x - pMin.x);
            if (crossProduct > 0.0f) {
                inside = !inside;
            }
        }

        pPrev = pCurr;
        distPrevSq = distCurrSq;
    }

    return inside;
}

static bool wb_is_in_polygon(joined_walk_polygon_t* poly, ng_point_t* point) {
    if (!poly->polygon.count || !wb_is_in_polygon_complex(&poly->polygon, point, true)) {
        return false;
    }

    for (int i = 0; i < poly->holes_count; i++) {
        NG_ASSERT(i < MAX_HOLES);
        ng_polygon_t* hole = &poly->holes[i];
        if (wb_is_in_polygon_complex(hole, point, false)) {
            return false;
        }
    }

    return true;
}

static bool wb_fudgePointInPoly(joined_walk_polygon_t* poly, ng_point_t point, ng_point_t* fudge_point) {
    if (wb_is_in_polygon(poly, &point)) {
        if (fudge_point) {
            *fudge_point = point;
        }
        return true;
    }

    for (int i = 0; i < NG_ARRAY_SIZE(wb_delta); i++) {
        NG_ASSERT(i < NG_ARRAY_SIZE(wb_delta));
        const ng_point_t* delta = &wb_delta[i];
        ng_point_t nudgedPoint;
        nudgedPoint.x = point.x + delta->x;
        nudgedPoint.y = point.y + delta->y;

        if (wb_is_in_polygon(poly, &nudgedPoint)) {
            if (fudge_point) {
                *fudge_point = nudgedPoint;
            }
            return true;
        }
    }

    return false;
}

static ng_point_t wb_closest_point_inside_poly(joined_walk_polygon_t* poly, ng_point_t target, float below_weight, float above_weight) {
    ng_point_t line_start = { 0.0f, 0.0f };
    ng_point_t line_end = { 0.0f, 0.0f };

    ng_point_t out_point = wb_closest_point_to(poly, target, &line_start, &line_end, below_weight, above_weight);

    out_point.x = (float)((int32_t)out_point.x);
    out_point.y = (float)((int32_t)out_point.y);

    bool matches_start = (out_point.x == line_start.x && out_point.y == line_start.y);
    bool matches_end   = (out_point.x == line_end.x   && out_point.y == line_end.y);

    if (!matches_start && !matches_end) {
        if (!wb_fudgePointInPoly(poly, out_point, &out_point)) {
            float dir_x = out_point.x - line_start.x;
            float dir_y = out_point.y - line_start.y;
            float dist = sqrtf(dir_x * dir_x + dir_y * dir_y);

            if (dist > 0.0f) {
                float norm_x = dir_x / dist;
                float norm_y = dir_y / dist;

                out_point.x -= norm_y;
                out_point.y += norm_x;
            }
        }
    }

    return out_point;
}

static bool wb_do_lines_intersect(ng_point_t p0, ng_point_t p1, ng_point_t p2, ng_point_t p3, float epsilon, ng_point_t* pi) {
    ng_point_t d1 = { p1.x - p0.x, p1.y - p0.y };
    float lenSq1 = (d1.x * d1.x) + (d1.y * d1.y);
    if (lenSq1 <= 1.1920929e-07f) {
        return false;
    }

    ng_point_t d2 = { p3.x - p2.x, p3.y - p2.y };
    ng_point_t deltaP = { p0.x - p2.x, p0.y - p2.y };
    float det = (d1.y * d2.x) - (d1.x * d2.y);
    if (fabs(det) < 1.1920929e-07f) {
        return false;
    }

    float invDet = 1.0f / det;
    float t1 = ((deltaP.x * d2.y) - (deltaP.y * d2.x)) * invDet;
    float t2 = ((deltaP.x * d1.y) - (deltaP.y * d1.x)) * invDet;

    float minBound = epsilon;
    float maxBound = 1.0f - epsilon;
    if (t1 <= minBound || t1 >= maxBound || t2 <= minBound || t2 >= maxBound) {
        return false;
    }

    if (pi) {
        pi->x = p0.x + (d1.x * t1);
        pi->y = p0.y + (d1.y * t1);
    }

    return true;
}

static bool wb_raycast_edges(joined_walk_polygon_t* walkpoly, ng_point_t start, ng_point_t end, ng_point_t move_dir, ng_point_t* p_out_intersection, ng_point_t* p_out_normal) {
    ng_point_t closestIntersection = { 0.0f, 0.0f };
    ng_point_t hitEdgeNormal = { 0.0f, 0.0f };
    
    float minDistanceSq = FLT_MAX;
    bool hasHit = false;
    ng_polygon_t* polygonList[17];
    int polygonCount = 0;
    
    if (walkpoly) {
        for (int i = 0; i < walkpoly->holes_count; ++i) {
            ng_polygon_t* subPoly = &walkpoly->holes[i];
            NG_ASSERT(polygonCount < 17);
            polygonList[polygonCount++] = subPoly;
        }
        
        if (walkpoly->polygon.count) {
            NG_ASSERT(polygonCount < 17);
            polygonList[polygonCount++] = &walkpoly->polygon;
        }
    }

    for (int i = 0; i < polygonCount; ++i) {
        NG_ASSERT(i < 17);
        ng_polygon_t* polyObj = polygonList[i];
        int numPoints = polyObj->count;

        if (numPoints <= 0) {
            continue;
        }

        for (int i = 0; i < numPoints; ++i) {
            ng_point_t* ptA = &polyObj->points[i];
            int nextIdx = (i == numPoints - 1) ? 0 : i + 1;
            ng_point_t* ptB = &polyObj->points[nextIdx];
            ng_point_t edgeStart = { ptA->x, ptA->y };
            ng_point_t edgeEnd   = { ptB->x, ptB->y };
            ng_point_t intersectionPoint = { 0.0f, 0.0f };

            bool intersects = wb_do_lines_intersect(start, end, edgeStart, edgeEnd, -0.001f, &intersectionPoint);
            if (intersects) {
                float dx = start.x - intersectionPoint.x;
                float dy = start.y - intersectionPoint.y;
                float distSq = (dx * dx) + (dy * dy);

                ng_point_t edgeDir = { edgeEnd.x - edgeStart.x, edgeEnd.y - edgeStart.y };
                float edgeLenSq = (edgeDir.x * edgeDir.x) + (edgeDir.y * edgeDir.y);

                ng_point_t edgeNormal = { 0.0f, 0.0f };
                if (edgeLenSq > 1.1920929e-07f) { // FLT_EPSILON
                    float invLen = 1.0f / sqrtf(edgeLenSq);
                    edgeNormal.x = edgeDir.y * invLen;
                    edgeNormal.y = -edgeDir.x * invLen;
                }

                if (distSq < minDistanceSq) {
                    minDistanceSq = distSq;
                    closestIntersection = intersectionPoint;
                    hitEdgeNormal = edgeNormal;
                    hasHit = true;
                }
            }
        }
    }

    if (p_out_intersection) {
        *p_out_intersection = closestIntersection;
    }

    if (p_out_normal) {
        *p_out_normal = hitEdgeNormal;
    }

    return hasHit;
}

static ng_point_t wb_closest_intersection(joined_walk_polygon_t* poly, ng_point_t start, ng_point_t end) {
    ng_point_t out_result = end;
    ng_point_t dir = { end.x - start.x, end.y - start.y };
    float distSq = dir.x * dir.x + dir.y * dir.y;
    ng_point_t normalizedDir = { 0.0f, 0.0f };
    float totalDistance = 0.0f;

    if (distSq > 1.1920929e-07f) { // FLT_EPSILON
        totalDistance = sqrtf(distSq);
        float invDist = 1.0f / totalDistance;
        normalizedDir.x = dir.x * invDist;
        normalizedDir.y = dir.y * invDist;
    }

    ng_point_t intersectionPoint = { 0.0f, 0.0f };
    ng_point_t hitNormal = { 0.0f, 0.0f };
    bool hit = wb_raycast_edges(poly, start, end, normalizedDir, &intersectionPoint, &hitNormal);
    if (!hit) {
        return out_result;
    }

    out_result = intersectionPoint;

    float hitDistX = start.x - intersectionPoint.x;
    float hitDistY = start.y - intersectionPoint.y;
    float hitDist = sqrtf(hitDistX * hitDistX + hitDistY * hitDistY);
    float remainingDist = totalDistance - hitDist;

    for (int iter = 0; iter < 10 && remainingDist > 0.0f; ++iter) {
        float dot = normalizedDir.x * hitNormal.x + normalizedDir.y * hitNormal.y;
        
        if (fabsf(dot) > state->wb_edge_sliding_limit) {
            break;
        }

        ng_point_t shiftedPoint;
        shiftedPoint.x = intersectionPoint.x - (-hitNormal.x * state->wb_edge_sliding_margin);
        shiftedPoint.y = intersectionPoint.y - (-hitNormal.y * state->wb_edge_sliding_margin);

        ng_point_t fudgedPoint;
        wb_fudgePointInPoly(poly, shiftedPoint, &fudgedPoint);

        ng_point_t slideTarget;
        slideTarget.x = fudgedPoint.x + normalizedDir.x * remainingDist;
        slideTarget.y = fudgedPoint.y + normalizedDir.y * remainingDist;

        hit = wb_raycast_edges(poly, fudgedPoint, slideTarget, normalizedDir, &intersectionPoint, &hitNormal);

        if (!hit) {
            if (wb_is_in_polygon(poly, &slideTarget)) {
                out_result = slideTarget;
            }
            break;
        }

        float stepDistX = intersectionPoint.x - start.x;
        float stepDistY = intersectionPoint.y - start.y;
        float stepDist = sqrtf(stepDistX * stepDistX + stepDistY * stepDistY);

        if (stepDist <= state->wb_edge_sliding_deadzone) {
            break;
        }

        remainingDist -= stepDist;
        out_result = intersectionPoint;
    }

    return out_result;
}

static void wb_line_with_points(ng_polygon_t* pResult, ng_point_t currentStart, ng_point_t intersectionPt) {
    NG_ASSERT(pResult);
    pResult->count = 2;
    pResult->points[0] = currentStart;
    pResult->points[1] = intersectionPt;
}

static bool wb_polygon_in_line_of_sight(ng_polygon_t* this, ng_point_t* start, ng_point_t* end, bool polygonIsHole) {
    bool checkInside = !polygonIsHole;

    if (wb_is_in_polygon_complex(this, start, checkInside) != checkInside) {
        return false;
    }
    if (wb_is_in_polygon_complex(this, end, checkInside) != checkInside) {
        return false;
    }

    float dx = fabs(end->x - start->x);
    float dy = fabs(end->y - start->y);

    if (dx <= 1.0f && dy <= 1.0f) {
        return true;
    }

    size_t pointCount = this->count;
    const float thresholdSq = 4.0f;

    for (size_t i = 0; i < pointCount; ++i) {
        ng_point_t* p2 = &this->points[i];
        ng_point_t* p3 = &this->points[(i + 1) % pointCount];

        ng_point_t intersectionPoint;
        if (wb_do_lines_intersect(*start, *end, *p2, *p3, 0, &intersectionPoint)) {
            float distToStartSq = (intersectionPoint.x - start->x) * (intersectionPoint.x - start->x)
                                + (intersectionPoint.y - start->y) * (intersectionPoint.y - start->y);

            if (distToStartSq > thresholdSq) {
                float distToEndSq = (intersectionPoint.x - end->x) * (intersectionPoint.x - end->x)
                                  + (intersectionPoint.y - end->y) * (intersectionPoint.y - end->y);

                if (distToEndSq > thresholdSq) {
                    return false;
                }
            }
        }
    }

    ng_point_t midpoint = {
        (start->x + end->x) * 0.5f,
        (start->y + end->y) * 0.5f
    };

    bool midpointIsInside = wb_is_in_polygon_complex(this, &midpoint, checkInside);

    if (polygonIsHole) {
        return !midpointIsInside;
    }

    return midpointIsInside;
}

static bool wb_joined_walk_in_line_of_sight(joined_walk_polygon_t* this, ng_point_t* start, ng_point_t* end) {
    if (!wb_polygon_in_line_of_sight(&this->polygon, start, end, false)) {
        return false;
    }

    for (int i = 0; i < this->holes_count; ++i) {
        NG_ASSERT(i < MAX_HOLES);
        ng_polygon_t* hole = &this->holes[i];
        if (!wb_polygon_in_line_of_sight(hole, start, end, true)) {
            return false;
        }
    }

    return true;
}

static void wb_clear_path_links(joined_walk_polygon_t* this, path_node_t* node) {
    if (this->path_link_table_dim <= 0) {
        return;
    }

    uint32_t node_index = node->link_index;
    for (int32_t i = 0; i < this->path_link_table_dim; ++i) {
        uint32_t incoming_index = node_index + i * this->path_link_table_max_dim;
        NG_ASSERT(incoming_index < this->path_link_table_count);
        path_link_t* incoming_link = &this->path_link_table[incoming_index];
        incoming_link->node = 0;
        incoming_link->status = 0;
        incoming_link->score = 0.0f;

        uint32_t outgoing_index = node_index * this->path_link_table_max_dim + i;
        NG_ASSERT(outgoing_index < this->path_link_table_count);
        path_link_t* outgoing_link = &this->path_link_table[outgoing_index];
        outgoing_link->node = 0;
        outgoing_link->status = 0;
        outgoing_link->score = 0.0f;
    }
}

static uint32_t wb_build_path_links(joined_walk_polygon_t* this, path_node_t* node) {
    if (!node) {
        return 0;
    }

    if (this->path_nodes_count <= 0) {
        node->needs_linking = false;
        return 0;
    }

    uint32_t link_count = 0;
    ng_point_t start_pos = node->location;

    for (int i = 0; i < this->path_nodes_count; ++i) {
        NG_ASSERT(i < MAX_PATH_NODES);
        path_node_t* target_node = &this->path_nodes[i];
        if (!target_node) {
            continue;
        }

        uint32_t index_start_to_target = node->link_index * this->path_link_table_max_dim + target_node->link_index;
        NG_ASSERT(index_start_to_target < this->path_link_table_count);
        path_link_t* link = &this->path_link_table[index_start_to_target];

        if (link->status == 0) {
            ng_point_t target_pos = target_node->location;

            uint32_t index_target_to_start = target_node->link_index * this->path_link_table_max_dim + node->link_index;
            NG_ASSERT(index_target_to_start < this->path_link_table_count);
            path_link_t* reverseLink = &this->path_link_table[index_target_to_start];

            if (start_pos.x == target_pos.x && start_pos.y == target_pos.y) {
                link->node = target_node;
                link->status = PLS_VISIBLE;
                link->score = 0.0f;

                reverseLink->node = node;
                reverseLink->status = PLS_VISIBLE;
                reverseLink->score = 0.0f;

                link_count++;
            } else if (wb_joined_walk_in_line_of_sight(this, &start_pos, &target_pos)) {
                float dx = start_pos.x - target_pos.x;
                float dy = start_pos.y - target_pos.y;
                float distance = sqrtf(dx * dx + dy * dy);

                link->node = target_node;
                link->status = PLS_VISIBLE;
                link->score = distance;

                reverseLink->node = node;
                reverseLink->status = PLS_VISIBLE;
                reverseLink->score = distance;

                link_count++;
            } else {
                link->node = target_node;
                link->status = PLS_NOT_VISIBLE;
                link->score = 0.0f;

                reverseLink->node = node;
                reverseLink->status = PLS_NOT_VISIBLE;
                reverseLink->score = 0.0f;
            }
        } else if (link->status == PLS_VISIBLE) {
            link_count++;
        }
    }

    node->needs_linking = false;

    return link_count;
}

static void wb_joined_walk_build_graph(joined_walk_polygon_t* self, uint8_t force_rebuild) {
    self->path_nodes_count = 0;

    for (uint32_t i = 0; i < self->polygon.count; ++i) {
        NG_ASSERT(i < MAX_PATH_NODES);
        path_node_t* node = &self->path_nodes[i];
        ng_point_t pt = self->polygon.points[i];
        node->old_location = pt;
        node->location = wb_closest_point_inside_poly(self, pt, 1.f, 1.f);
        NG_ASSERT(self->path_nodes_count < MAX_PATH_NODES);
        node->link_index = self->path_nodes_count++;
        node->needs_linking = true;
        node->parent = NULL;
    }

    for (size_t h = 0; h < self->holes_count; ++h) {
        NG_ASSERT(h < MAX_HOLES);
        ng_polygon_t* hole = &self->holes[h];
        for (size_t i = 0; i < hole->count; ++i) {
            NG_ASSERT(self->path_nodes_count < MAX_PATH_NODES);
            path_node_t* node = &self->path_nodes[self->path_nodes_count];
            NG_ASSERT(i < MAX_POLYGON_POINTS);
            ng_point_t pt = hole->points[i];
            node->old_location = pt;
            node->location = wb_closest_point_inside_poly(self, pt, 1.f, 1.f);
            NG_ASSERT(self->path_nodes_count < MAX_PATH_NODES);
            node->link_index = self->path_nodes_count++;
            node->needs_linking = true;
            node->parent = NULL;
        }
    }

    self->path_link_table_dim = self->path_nodes_count;
    self->path_link_table_max_dim = self->path_link_table_dim + 2;
    
    if(self->path_link_table) {
        free(self->path_link_table);
    }
    size_t total_elements = self->path_link_table_max_dim * self->path_link_table_max_dim;
    self->path_link_table_count = total_elements;
    self->path_link_table = (path_link_t*)calloc(total_elements, sizeof(path_link_t));

    if (force_rebuild) {
        for (size_t i = 0; i < self->path_nodes_count; ++i) {
            NG_ASSERT(i < MAX_PATH_NODES);
            wb_build_path_links(self, &self->path_nodes[i]);
        }
        self->incremental_linking = 0;
    } else {
        self->incremental_linking = self->path_link_table_dim;
    }
}

static void wb_build_graph(walkboxes_t* this, uint8_t force_rebuild) {
    if (force_rebuild) {
        this->needs_glue_walkboxes = true;
        this->needs_build_graph = true;

        wb_build_glued_walkbox_and_paths(this);

        this->needs_glue_walkboxes = false;
        this->needs_build_graph = true;
    } 
    else if (this->needs_glue_walkboxes) {
        wb_build_glued_walkbox_and_paths(this);

        this->needs_glue_walkboxes = false;
        this->needs_build_graph = true;
    } 
    else if (!this->needs_build_graph) {
        return;
    }

    for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
        NG_ASSERT(i < 20);
        joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
        if (poly) {
            wb_joined_walk_build_graph(poly, force_rebuild);
        }
    }

    this->needs_build_graph = false;
}

static float distance(ng_point_t p1, ng_point_t p2) {
  float x = p2.x - p1.x;
  float y = p2.y - p1.y;
  return sqrtf(x*x + y*y);
}

static void wb_reverse_path(ng_polygon_t* pResult) {
    for (uint32_t i = 0; i < pResult->count / 2; ++i) {
        NG_ASSERT(i < MAX_POLYGON_POINTS);
        ng_point_t temp = pResult->points[i];
        pResult->points[i] = pResult->points[pResult->count - 1 - i];
        NG_ASSERT((pResult->count - 1 -i) < MAX_POLYGON_POINTS);
        pResult->points[pResult->count - 1 - i] = temp;
    }
}

static void wb_do_a_star_search(ng_polygon_t* pResult, joined_walk_polygon_t* this, path_node_t* start_node, path_node_t* end_node, ng_point_t* p_additional_start_point) {
    pResult->count = 0;
    if (!start_node || !end_node) {
        return;
    }

    path_node_t* openList[MAX_OPEN_LIST];
    uint32_t open_list_count = 1;
    path_node_t* closedList[MAX_CLOSED_LIST];
    uint32_t closed_list_count = 0;

    openList[0] = start_node;
    start_node->g_score = 0.0f;
    start_node->f_score = distance(start_node->location, end_node->location);

    while (open_list_count > 0)  {
        path_node_t* current = 0;
        float lowest_FS_core = FLT_MAX;

        for (uint32_t i = 0; i < open_list_count; ++i) {
            NG_ASSERT(i < MAX_OPEN_LIST);
            path_node_t* node = openList[i];
            if (node->f_score < lowest_FS_core) {
                lowest_FS_core = node->f_score;
                current = node;
            }
        }

        if (!current) {
            break;
        }

        if (current == end_node) {
            path_node_t* path_walker = current;
            while (path_walker) {
                NG_ASSERT(pResult->count < MAX_POLYGON_POINTS);
                pResult->points[pResult->count++] = path_walker->location;
                path_walker = path_walker->parent;
            }

            if (p_additional_start_point) {
                NG_ASSERT(pResult->count < MAX_POLYGON_POINTS);
                pResult->points[pResult->count++] = *p_additional_start_point;
            }

            wb_reverse_path(pResult);
            break;
        }

        for (uint32_t i = 0; i < open_list_count; ++i) {
            NG_ASSERT(i < MAX_OPEN_LIST);
            if (openList[i] == current) {
                openList[i] = openList[open_list_count - 1];
                --open_list_count;
                break;
            }
        }
        NG_ASSERT(closed_list_count < MAX_CLOSED_LIST);
        closedList[closed_list_count++] = current;

        if (current->needs_linking) {
            wb_build_path_links(this, current);
        }

        uint32_t linkTableDim = this->path_link_table_dim;
        if (linkTableDim > 0) {
            uint32_t rowOffset = current->link_index * this->path_link_table_max_dim;
            NG_ASSERT(rowOffset < this->path_link_table_count);
            path_link_t* linkRow = &this->path_link_table[rowOffset];

            for (uint32_t i = 0; i < linkTableDim; ++i) {
                NG_ASSERT((rowOffset + i) < this->path_link_table_count);
                path_link_t* link = &linkRow[i];
                if (link->status == PLS_VISIBLE)  {
                    path_node_t* neighbor = link->node;
                    bool isInClosedList = false;
                    for (uint32_t i = 0; i < closed_list_count; ++i) {
                        NG_ASSERT(i < MAX_CLOSED_LIST);
                        if (closedList[i] == neighbor) {
                            isInClosedList = true;
                            break;
                        }
                    }
                    if (isInClosedList) {
                        continue;
                    }

                    float tentativeGScore = current->g_score + link->score;
                    bool isNewNode = true;
                    for (uint32_t i = 0; i < open_list_count; ++i) {
                        NG_ASSERT(i < MAX_OPEN_LIST);
                        if (openList[i] == neighbor) {
                            isNewNode = false;
                            break;
                        }
                    }
                    if (isNewNode || tentativeGScore < neighbor->g_score) {
                        neighbor->parent = current;
                        neighbor->g_score = tentativeGScore;
                        neighbor->f_score = tentativeGScore + distance(neighbor->location, end_node->location);

                        if (isNewNode) {
                            NG_ASSERT(open_list_count < MAX_OPEN_LIST);
                            openList[open_list_count++] = neighbor;
                        }
                    }
                }
            }
        }
    }
}

static bool wb_joined_walk_find_walk_path(joined_walk_polygon_t* this, ng_point_t start, ng_point_t end, uint32_t options, ng_point_t* pAdditionalStartPoint, ng_polygon_t* pResult) {
    ng_point_t currentStart = start;
    ng_point_t currentEnd = end;

    // if (settings.DEBUG_WALKBOXES == 1) {
    //     GGInfo("Walking from %d, %d to %d, %d", 
    //            (int)currentStart.x, (int)currentStart.y, 
    //            (int)currentEnd.x, (int)currentEnd.y);
    // }

    if (options & 1) {
        ng_point_t intersectionPt = wb_closest_intersection(this, currentStart, currentEnd);

        float dx = currentStart.x - intersectionPt.x;
        float dy = currentStart.y - intersectionPt.y;
        float distSq = (dx * dx) + (dy * dy);
        float dist = sqrtf(distSq);

        if (dist < 1.1920929e-07f) {
            currentStart = wb_closest_point_inside_poly(this, currentStart, 1.f, 1.f);
            intersectionPt = wb_closest_intersection(this, currentStart, currentEnd);
        }

        if (!wb_fudgePointInPoly(this, intersectionPt, &intersectionPt)) {
            return false;
        }

        wb_line_with_points(pResult, currentStart, intersectionPt);
        return true;
    }

    if (!wb_is_in_polygon(this, &currentStart)) {
        ng_point_t nearestStart = wb_closest_point_inside_poly(this, currentStart, 1.f, 1.f);

        if (!wb_is_in_polygon(this, &nearestStart)) {
            fprintf(stderr, "Couldnt find a valid start point inside of the polygon\n");
        }
        currentStart = nearestStart;
    }

    if (!wb_is_in_polygon(this, &currentEnd)) {
        ng_point_t nearestEnd = wb_closest_point_inside_poly(this, currentEnd, 1.f, 1.f);

        if (!wb_is_in_polygon(this, &nearestEnd)) {
            fprintf(stderr, "Couldnt find a valid end point inside of the polygon\n");
        }
        currentEnd = nearestEnd;
    }

    if (wb_joined_walk_in_line_of_sight(this, &currentStart, &currentEnd)) {
        wb_line_with_points(pResult, currentStart, currentEnd);
        return true;
    }

    NG_ASSERT(this->path_nodes_count < MAX_PATH_NODES);
    path_node_t* startNode = &this->path_nodes[this->path_nodes_count];
    startNode->location = currentStart;
    startNode->link_index = this->path_nodes_count++;

    NG_ASSERT(this->path_nodes_count < MAX_PATH_NODES);
    path_node_t* endNode = &this->path_nodes[this->path_nodes_count];
    endNode->location = currentEnd;
    endNode->link_index = this->path_nodes_count++;

    this->path_link_table_dim += 2;

    wb_build_path_links(this, startNode);
    wb_build_path_links(this, endNode);

    for (uint32_t i = 0; i < this->path_nodes_count; ++i) {
        NG_ASSERT(i < MAX_PATH_NODES);
        path_node_t* node = &this->path_nodes[i];
        node->g_score = FLT_MAX;
        node->f_score = FLT_MAX;
        node->parent = NULL;
    }

    wb_do_a_star_search(pResult, this, startNode, endNode, pAdditionalStartPoint);

    wb_clear_path_links(this, startNode);
    wb_clear_path_links(this, endNode);
    this->path_link_table_dim -= 2;

    if (this->path_nodes_count) {
        --this->path_nodes_count;
    }

    if (this->path_nodes_count) {
        --this->path_nodes_count;
    }

    if (pResult->count == 0) {
        fprintf(stderr, "Can't find a valid walkbox path\n");
        return false;
    }
    return true;
}

static void wb_find_walk_path(ng_polygon_t* result, walkboxes_t* this, ng_point_t start, ng_point_t end, uint32_t options) {
    result->count = 0;
    wb_build_graph(this, 0);

    joined_walk_polygon_t* containingPoly = 0;

    for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
        NG_ASSERT(i < 20);
        joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
        if (wb_is_in_polygon(poly, &start)) {
            if (containingPoly) {
                fprintf(stderr, "Internal error! Somehow I am inside two glued walk polys at once?\n");
            }
            containingPoly = poly;
        }
    }

    if (containingPoly) {
        wb_joined_walk_find_walk_path(containingPoly, start, end, options, 0, result);
        return;
    }

    joined_walk_polygon_t* closestPoly = 0;
    ng_point_t closestStartPt = { 0.0f, 0.0f };
    float minDistanceSq = FLT_MAX;

    for (uint32_t i = 0; i < this->glued_walk_polys_count; ++i) {
        NG_ASSERT(i < 20);
        joined_walk_polygon_t* poly = &this->glued_walk_polys[i];
        ng_point_t projectedPt = wb_closest_point_inside_poly(poly, start, 1.f, 1.f);
        float distSq = (projectedPt.x - start.x)*(projectedPt.x - start.x) + (projectedPt.y - start.y)*(projectedPt.y - start.y);

        if (distSq < minDistanceSq) {
            minDistanceSq = distSq;
            closestStartPt = projectedPt;
            closestPoly = poly;
        }
    }

    if (!closestPoly) {
        fprintf(stderr, "Unable to find a good start Pos\n");
        return;
    }

    wb_joined_walk_find_walk_path(closestPoly, closestStartPt, end, options, &start, result);
}

static void wb_debug_draw_circle(float cx, float cy, float radius) {
    const int segments = 12;
    sgl_begin_line_strip();
    for (int i = 0; i <= segments; ++i) {
        float angle = (2.0f * (float)M_PI * i) / segments;
        sgl_v2f(cx + cosf(angle) * radius, cy + sinf(angle) * radius);
    }
    sgl_end();
}

static void wb_debug_draw(walkboxes_t* this) {
    for (uint32_t p = 0; p < this->glued_walk_polys_count; ++p) {
        joined_walk_polygon_t* poly = &this->glued_walk_polys[p];

        sgl_c3b(0, 255, 0);
        sgl_begin_line_strip();
        for (uint32_t i = 0; i <= poly->polygon.count; ++i) {
            ng_point_t pt = poly->polygon.points[i % poly->polygon.count];
            pt = room_to_screen(pt, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
            sgl_v2f(pt.x, pt.y);
        }
        sgl_end();

        sgl_c3b(255, 0, 0);
        for (uint32_t h = 0; h < poly->holes_count; ++h) {
            ng_polygon_t* hole = &poly->holes[h];
            sgl_c3b(255, 0, 0);
            sgl_begin_line_strip();
            for (uint32_t i = 0; i <= hole->count; ++i) {
                ng_point_t pt = hole->points[i % hole->count];
                pt = room_to_screen(pt, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
                sgl_v2f(pt.x, pt.y);
            }
            sgl_end();
        }

        sgl_c3b(255, 255, 0);
        for (int i = 0; i < poly->path_nodes_count; ++i) {
            path_node_t* node = &poly->path_nodes[i];
            ng_point_t pt = room_to_screen(node->location, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
            wb_debug_draw_circle(pt.x, pt.y, 3.0f);
        }
    }
}

static void wb_debug_draw_path(ng_polygon_t* result) {
     if (result->count < 2) {
        return;
    }

    sgl_c3b(255, 0, 255);
    sgl_begin_line_strip();
    for (uint32_t i = 0; i < result->count; ++i) {
        ng_point_t pt = room_to_screen(result->points[i], CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
        sgl_v2f(pt.x, pt.y);
    }
    sgl_end();

    for (uint32_t i = 0; i < result->count; ++i) {
        ng_point_t pt = room_to_screen(result->points[i], CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
        wb_debug_draw_circle(pt.x, pt.y, 2.0f);
    }
}

static void wb_joined_walk_update(joined_walk_polygon_t* this, float delta) {
    uint32_t incrementalLinking = this->incremental_linking;
    if (incrementalLinking == 0) {
        return;
    }

    this->incremental_linking = incrementalLinking - 1;
    if (this->path_nodes_count == 0 || (incrementalLinking - 1) >= (uint32_t)this->path_nodes_count) {
        wb_build_path_links(this, NULL);
        return;
    }

    wb_build_path_links(this, &this->path_nodes[incrementalLinking - 1]);
}

static void wb_update(walkboxes_t* self, float delta) {
    if (!self) return;

    wb_build_graph(self, 0);

    for (size_t i = 0; i < self->glued_walk_polys_count; ++i) {
        joined_walk_polygon_t* poly = &self->glued_walk_polys[i];
        wb_joined_walk_update(poly, delta);
    }
}

static int32_t wb_walkboxes_hidden(walkboxes_t* walkboxes, ng_string_t name, uint8_t state) {
    if (!walkboxes) return 0;

    bool modified = false;
    int32_t count = 0;

    for (uint32_t i=0; i < walkboxes->walkboxes_count; i++) {
        walkbox_t* box = &walkboxes->walkboxes[i];
        if (!box) continue;

        if (name.size) {
            if (!box->name.size) continue;

            if (!str_equals(box->name, name)) continue;
        }

        if (box->hidden != state) {
            modified = true;
            box->hidden = state;
        }
        count++;
    }

    if (modified) {
        walkboxes->needs_glue_walkboxes = 1;
        walkboxes->needs_build_graph = 1;
        return count;
    }

    return 0;
}

// static ng_point_t wb_findWalkPoint(walkboxes_t* this, ng_point_t from, ng_point_t pos) {
//     ng_point_t build_pt = wb_build_graph(this, 0);
//     int32_t _number = -1;

//     if (build_pt.x != -1234567.0f || build_pt.y != -1234567.0f) {
//         ng_point_t dummy_pos = { -1234567.0f, -1234567.0f };
        
//         walkbox_t* box = wb_find_walkbox_at_point(this, build_pt, dummy_pos);
//         if (box) {
//             _number = box->number;
//         }
//     }

//     ng_point_t result = pos;

//     float min_distance = 3.402823466e+38f;

//     for (uint32_t i = 0; i < this->walkboxes_count; i++) {
//         walkbox_t* box = &this->walkboxes[i];
//         if (!box || box->hidden || !box->polygon.count)
//             continue;

//         if (_number != -1 && !(box->flags & (1U << (_number - 1))))
//             continue;

//         ng_point_t temp_pt;
//         ng_point_t closest = wb_closestPointTo(&box->polygon, &temp_pt, pos, NULL, NULL);
        
//         if (closest) {
//             float dx = closest->x - from.x;
//             float dy = closest->y - from.y;
//             float distance = sqrtf((dx * dx) + (dy * dy));

//             if (distance <= min_distance) {
//                 result.x = closest->x;
//                 result.y = closest->y;
//                 min_distance = distance;
//             }
//         }
//     }

//     return result;
// }
