#ifndef VISUALIZATION_HPP
#define VISUALIZATION_HPP

#include <CGAL/IO/Color.h>
#include <CGAL/Graphics_scene.h>
#include <CGAL/draw_polygon_2.h>
#include <CGAL/Graphics_scene_options.h>

#include "cgal_types.hpp"

using Color = CGAL::IO::Color;
using Scene = CGAL::Graphics_scene;
using PolygonSceneOptions = CGAL::Graphics_scene_options<
    Polygon,
    Polygon::Vertex_const_iterator,
    Polygon::Vertex_const_iterator,
    void*>;
using PolygonSetSceneOptions = CGAL::Graphics_scene_options<
    PolygonSet::Arrangement_2,
    PolygonSet::Arrangement_2::Vertex_const_handle,
    PolygonSet::Arrangement_2::Halfedge_const_handle,
    PolygonSet::Arrangement_2::Face_const_handle>;

Color random_color();

void visualize_holed_polygon(const HoledPolygon& hole_polygon, Scene& scene);

void visualize_polygon_set(const PolygonSet& polygon_set, Scene& scene, const Color& coverage_color);

// TODO: This is really messed up for holes.
// Figure out how to get transparency/alpha values working
template <typename R>
void visualize(const HoledPolygon& wall_space, const R& sccs) {
    Scene scene;
    
    for (const auto& [_1, scc_coverage, _2] : sccs) {
        Color coverage_color = random_color();
        visualize_polygon_set(scc_coverage, scene, coverage_color);
    }

    visualize_holed_polygon(wall_space, scene);

    CGAL::draw_graphics_scene(scene);
}

#endif
