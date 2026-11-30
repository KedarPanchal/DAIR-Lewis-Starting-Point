#include "visualization.hpp"

#include <random>

#include <CGAL/draw_polygon_2.h>
#include <CGAL/draw_arrangement_2.h>
#include <CGAL/Random.h>

#include "cgal_types.hpp"

// -- HELPER FUNCTIONS --------------------------------------------------------
Color random_color() {
    static std::random_device seed_gen;
    static CGAL::Random rand(seed_gen());

    unsigned int r = rand.get_int(0, 256);
    unsigned int g = rand.get_int(0, 256);
    unsigned int b = rand.get_int(0, 256);
    return CGAL::IO::Color(r, g, b, 60);
}

void visualize_holed_polygon(const HoledPolygon& hole_polygon, Scene& scene) {
    PolygonSceneOptions hole_options;
    hole_options.colored_vertex =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return false;
        };
    hole_options.colored_edge =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return true;
        };
    hole_options.edge_color =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return Color(0, 0, 0);
        };
    hole_options.colored_face = [](const Polygon&, void*) {
        return true;
    };
    hole_options.face_color = [](const Polygon&, void*) {
        return Color(0, 0, 0);
    };

    for (const auto& hole : hole_polygon.holes()) {
        CGAL::add_to_graphics_scene(hole, scene, hole_options);
    }

    PolygonSceneOptions wall_boundary_options;
    wall_boundary_options.colored_vertex =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return false;
        };
    wall_boundary_options.colored_edge =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return true;
        };
    wall_boundary_options.edge_color =
        [](const Polygon&, Polygon::Vertex_const_iterator) {
            return Color(0, 0, 0);
        };
    wall_boundary_options.colored_face = [](const Polygon&, void*) {
        return true;
    };
    wall_boundary_options.face_color = [](const Polygon&, void*) {
        return Color(255, 255, 255);
    };

    CGAL::add_to_graphics_scene(hole_polygon.outer_boundary(), scene, wall_boundary_options);
}

void visualize_polygon_set(const PolygonSet& polygon_set, Scene& scene, const Color& coverage_color) {
    PolygonSetSceneOptions coverage_options;
    coverage_options.colored_vertex =
        [](const PolygonSet::Arrangement_2&,
           PolygonSet::Arrangement_2::Vertex_const_handle) {
            return false;
        };
    coverage_options.colored_edge =
        [](const PolygonSet::Arrangement_2&,
           PolygonSet::Arrangement_2::Halfedge_const_handle) {
            return true;
        };
    coverage_options.edge_color =
        [&](const PolygonSet::Arrangement_2&,
           PolygonSet::Arrangement_2::Halfedge_const_handle) {
            return coverage_color;
        };
    coverage_options.colored_face =
        [](const PolygonSet::Arrangement_2&,
           PolygonSet::Arrangement_2::Face_const_handle) {
            return true;
        };
    coverage_options.face_color =
        [](const PolygonSet::Arrangement_2&,
            PolygonSet::Arrangement_2::Face_const_handle) {
            return Color(255, 255, 255);
        };

    CGAL::add_to_graphics_scene(
        polygon_set.arrangement(), scene, coverage_options);
}
