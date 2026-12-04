#include "../src/nglib.h"

static void set_polygon(ng_polygon_t *polygon, const ng_point_t *points, size_t count) {
	assert(count <= MAX_POLYGON_POINTS);
	polygon->count = (uint32_t)count;
	memcpy(polygon->points, points, count * sizeof(*points));
}

static void assert_valid_path(joined_walk_polygon_t *poly, ng_polygon_t *path, ng_point_t start, ng_point_t end) {
	assert(path->count >= 2);
	assert(path->points[0].x == start.x && path->points[0].y == start.y);
	assert(path->points[path->count - 1].x == end.x && path->points[path->count - 1].y == end.y);
	for (uint32_t i = 1; i < path->count; ++i) {
		assert(wb_joined_walk_in_line_of_sight(poly, &path->points[i - 1], &path->points[i]));
	}
}

static void test_visibility(void) {
	joined_walk_polygon_t poly = {0};
	const ng_point_t outer[] = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
	const ng_point_t hole[] = {{4, 4}, {6, 4}, {6, 6}, {4, 6}};
	set_polygon(&poly.polygon, outer, NG_ARRAY_SIZE(outer));
	set_polygon(&poly.holes[0], hole, NG_ARRAY_SIZE(hole));
	poly.holes_count = 1;

	ng_point_t a = {1, 5}, b = {9, 5};
	assert(!wb_joined_walk_in_line_of_sight(&poly, &a, &b));
	a = (ng_point_t){4, 4};
	b = (ng_point_t){6, 4};
	assert(wb_joined_walk_in_line_of_sight(&poly, &a, &b));
	const ng_point_t small_hole[] = {{4.8f, 4.8f}, {5.2f, 4.8f}, {5.2f, 5.2f}, {4.8f, 5.2f}};
	set_polygon(&poly.holes[0], small_hole, NG_ARRAY_SIZE(small_hole));
	a = (ng_point_t){4.6f, 5};
	b = (ng_point_t){5.4f, 5};
	assert(wb_joined_walk_in_line_of_sight(&poly, &a, &b));

	const ng_point_t large_outer[] = {{0, 0}, {100, 0}, {100, 100}, {0, 100}};
	set_polygon(&poly.polygon, large_outer, NG_ARRAY_SIZE(large_outer));
	a = (ng_point_t){50, 0.001f};
	assert(!wb_is_in_polygon_complex(&poly.polygon, &a, false));
	assert(wb_is_in_polygon_complex(&poly.polygon, &a, true));
}

static void test_edge_raycast(void) {
	joined_walk_polygon_t poly = {0};
	const ng_point_t outer[] = {{0, 0}, {100, 0}, {100, 100}, {0, 100}};
	set_polygon(&poly.polygon, outer, NG_ARRAY_SIZE(outer));
	ng_point_t hit, tangent;

	assert(!wb_raycast_edges(&poly, (ng_point_t){100, 50}, (ng_point_t){50, 50},
		(ng_point_t){-1, 0}, &hit, &tangent));
	assert(wb_raycast_edges(&poly, (ng_point_t){50, 50}, (ng_point_t){150, 50},
		(ng_point_t){1, 0}, &hit, &tangent));
	assert(hit.x == 100 && hit.y == 50);
	assert(tangent.x == 0 && tangent.y == 1);

	const ng_point_t hole[] = {{40, 40}, {40, 60}, {60, 60}, {60, 40}};
	set_polygon(&poly.holes[0], hole, NG_ARRAY_SIZE(hole));
	poly.holes_count = 1;
	assert(!wb_raycast_edges(&poly, (ng_point_t){40, 50}, (ng_point_t){20, 50},
		(ng_point_t){-1, 0}, &hit, &tangent));
	assert(wb_raycast_edges(&poly, (ng_point_t){20, 50}, (ng_point_t){50, 50},
		(ng_point_t){1, 0}, &hit, &tangent));
	assert(hit.x == 40 && hit.y == 50);
	assert(tangent.x == 0 && tangent.y == 1);

	assert(!wb_do_lines_intersect((ng_point_t){0, 0}, (ng_point_t){1000, 0},
		(ng_point_t){0, -0.000000005f}, (ng_point_t){1000, 0.000000005f}, 0, NULL));
}

static void test_walkbox_settings(void) {
	state = calloc(1, sizeof(*state));
	assert(state);
	state->wb_long_edge_length = 300.0f;
	state->wb_edge_sliding_limit = 50.0f;
	state->wb_edge_sliding_margin = 10.0f;
	state->wb_edge_sliding_deadzone = 5.0f;

	ng_value_t props = ng_dictionary(NULL);
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingLimit"), ng_float(0.1f));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingMargin"), ng_float(0.25f));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingDeadzone"), ng_integer(1));
	dink_thread_t thread = {0};
	thread.stack.data[0] = props;
	cmdWalkboxSettings(&thread, 1);
	assert(state->wb_long_edge_length == 300.0f);
	assert(state->wb_edge_sliding_limit == 0.1f);
	assert(state->wb_edge_sliding_margin == 0.25f);
	assert(state->wb_edge_sliding_deadzone == 1.0f);

	ng_dict_set(NULL, ng_dict(props), NG_STRING("longEdgeLength"), ng_integer(200));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingLimit"), ng_integer(2));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingMargin"), ng_integer(3));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("edgeSlidingDeadzone"), ng_float(0.5f));
	cmdWalkboxSettings(&thread, 1);
	assert(state->wb_long_edge_length == 200.0f);
	assert(state->wb_edge_sliding_limit == 2.0f);
	assert(state->wb_edge_sliding_margin == 3.0f);
	assert(state->wb_edge_sliding_deadzone == 0.5f);
	free(state);
	state = NULL;
}

static void test_sliding_mode(void) {
	app_state_t *test_state = calloc(1, sizeof(*test_state));
	assert(test_state);
	state = test_state;
	state->wb_edge_sliding_limit = 0.1f;
	state->wb_edge_sliding_margin = 0.25f;
	state->wb_edge_sliding_deadzone = 1.0f;
	joined_walk_polygon_t poly = {0};
	const ng_point_t outer[] = {{0, 0}, {100, 0}, {100, 100}, {0, 100}};
	set_polygon(&poly.polygon, outer, NG_ARRAY_SIZE(outer));

	ng_polygon_t path;
	assert(wb_joined_walk_find_walk_path(&poly, (ng_point_t){100, 50}, (ng_point_t){50, 50}, 1, NULL, &path));
	assert(path.count == 2 && path.points[1].x == 50 && path.points[1].y == 50);
	assert(wb_joined_walk_find_walk_path(&poly, (ng_point_t){50, 50}, (ng_point_t){150, 50}, 1, NULL, &path));
	assert(path.count == 2 && path.points[1].x == 100 && path.points[1].y == 50);
	ng_point_t slid = wb_closest_intersection(&poly, (ng_point_t){50, 20}, (ng_point_t){110, 110});
	assert(fabsf(slid.x - 100) < 0.01f);
	assert(fabsf(slid.y - 95.375f) < 0.02f);
	free(test_state);
	state = NULL;
}

static void test_detour_and_repeated_search(void) {
	joined_walk_polygon_t poly = {0};
	const ng_point_t u_shape[] = {
		{0, 0}, {10, 0}, {10, 10}, {7, 10},
		{7, 3}, {3, 3}, {3, 10}, {0, 10}
	};
	set_polygon(&poly.polygon, u_shape, NG_ARRAY_SIZE(u_shape));
	wb_joined_walk_build_graph(&poly, 0);

	ng_point_t start = {8, 8}, end = {2, 8};
	ng_polygon_t path;
	assert(wb_joined_walk_find_walk_path(&poly, start, end, 0, NULL, &path));
	assert_valid_path(&poly, &path, start, end);
	assert(path.count >= 4);
	assert(path.points[1].y < start.y);
	assert(wb_joined_walk_find_walk_path(&poly, end, start, 0, NULL, &path));
	assert_valid_path(&poly, &path, end, start);

	ng_point_t original = {-1, 1};
	start = (ng_point_t){0, 1};
	end = (ng_point_t){2, 1};
	assert(wb_joined_walk_find_walk_path(&poly, start, end, 0, &original, &path));
	assert(path.count == 2);
	assert(path.points[0].x == start.x && path.points[1].x == end.x);
	free(poly.path_link_table);
}

static void test_equal_score_order(void) {
	joined_walk_polygon_t poly = {0};
	poly.path_nodes_count = 5;
	poly.path_link_table_dim = 5;
	poly.path_link_table_max_dim = 5;
	poly.path_link_table_count = 25;
	path_link_t links[25] = {0};
	poly.path_link_table = links;
	const ng_point_t points[] = {{0, 0}, {0, 1}, {1, 0}, {-1, 0}, {0, 0}};
	for (uint32_t i = 0; i < poly.path_nodes_count; ++i) {
		poly.path_nodes[i].link_index = i;
		poly.path_nodes[i].location = points[i];
	}
	for (uint32_t i = 1; i <= 3; ++i) {
		links[i] = (path_link_t){&poly.path_nodes[i], PLS_VISIBLE, 1};
	}
	links[2 * 5 + 4] = (path_link_t){&poly.path_nodes[4], PLS_VISIBLE, 1};
	links[3 * 5 + 4] = (path_link_t){&poly.path_nodes[4], PLS_VISIBLE, 1};
	ng_polygon_t path;
	wb_do_a_star_search(&path, &poly, &poly.path_nodes[0], &poly.path_nodes[4], NULL);
	assert(path.count == 3);
	assert(path.points[1].x == 1 && path.points[1].y == 0);
}

static void test_large_open_list(void) {
	joined_walk_polygon_t poly = {0};
	const uint32_t end_index = 161;
	poly.path_nodes_count = end_index + 1;
	poly.path_link_table_dim = poly.path_nodes_count;
	poly.path_link_table_max_dim = poly.path_nodes_count;
	poly.path_link_table_count = poly.path_nodes_count * poly.path_nodes_count;
	poly.path_link_table = calloc(poly.path_link_table_count, sizeof(*poly.path_link_table));
	assert(poly.path_link_table);

	for (uint32_t i = 0; i < poly.path_nodes_count; ++i) {
		poly.path_nodes[i].link_index = i;
		poly.path_nodes[i].location = (ng_point_t){(float)i, 0};
	}
	for (uint32_t i = 1; i < end_index; ++i) {
		poly.path_link_table[i] = (path_link_t){&poly.path_nodes[i], PLS_VISIBLE, 1};
	}
	poly.path_link_table[(end_index - 1) * poly.path_link_table_max_dim + end_index] =
		(path_link_t){&poly.path_nodes[end_index], PLS_VISIBLE, 1};

	ng_polygon_t path;
	wb_do_a_star_search(&path, &poly, &poly.path_nodes[0], &poly.path_nodes[end_index], NULL);
	assert(path.count == 3);
	assert(path.points[2].x == (float)end_index);
	free(poly.path_link_table);
}

static void test_path_exceeding_result_capacity(void) {
	joined_walk_polygon_t poly = {0};
	poly.path_nodes_count = 600;
	poly.path_link_table_dim = poly.path_nodes_count;
	poly.path_link_table_max_dim = poly.path_nodes_count;
	poly.path_link_table_count = poly.path_nodes_count * poly.path_nodes_count;
	poly.path_link_table = calloc(poly.path_link_table_count, sizeof(*poly.path_link_table));
	assert(poly.path_link_table);

	for (uint32_t i = 0; i < poly.path_nodes_count; ++i) {
		poly.path_nodes[i].link_index = i;
		poly.path_nodes[i].location = (ng_point_t){(float)i, 0};
		if (i > 0) {
			poly.path_link_table[(i - 1) * poly.path_link_table_max_dim + i] =
				(path_link_t){&poly.path_nodes[i], PLS_VISIBLE, 1};
		}
	}

	ng_polygon_t path;
	wb_do_a_star_search(&path, &poly, &poly.path_nodes[0], &poly.path_nodes[599], NULL);
	assert(path.count == 0);
	free(poly.path_link_table);
}

int main(void) {
	test_visibility();
	test_edge_raycast();
	test_walkbox_settings();
	test_sliding_mode();
	test_detour_and_repeated_search();
	test_equal_score_order();
	test_large_open_list();
	test_path_exceeding_result_capacity();
	return 0;
}
