#include "graph_construction.hpp"

#include <iostream>
#include <optional>
#include <tuple>
#include <vector>

#include <sqlite3.h>

#include <CGAL/squared_distance_2.h>
#include <CGAL/Circle_2.h>
#include <CGAL/convex_hull_2.h>
#include <CGAL/Kernel/global_functions.h>
#include <CGAL/enum.h>
#include <CGAL/create_offset_polygons_from_polygon_with_holes_2.h>

#include <boost/container/small_vector.hpp>
#include <boost/multiprecision/mpfr.hpp>
#include <boost/math/constants/constants.hpp>

#include "cgal_types.hpp"
#include "cache.hpp"

// -- HELPER FUNCTIONS --------------------------------------------------------

// Hash value function for boost::hash_combine
size_t hash_value(const Node& node) {
    return std::hash<size_t>()(node.ID());
}

// -- GRAPH CONSTRUCTION ALGORITHM --------------------------------------------

// add_layer algorithm from Lewis's doctoral dissertation (Algorithm 3)
void add_layer_helper(
        const Polygon& w, 
        Graph& g, 
        fscalar l, 
        fscalar o_max, 
        const HoledPolygon& space
        ) {
    static size_t node_id = 0;

    for (const auto& edge : w.edges()) {
        fscalar length = CGAL::sqrt(edge.squared_length());
        Vector unit_vector = edge.to_vector() / length;
        if (length == l) {
            // Add segment *eit as a node of g
            Node node{node_id++, edge, &space};
            g[node] = std::vector<std::tuple<Node, Vector, sqlite3_int64>>{};
        } else if (length > l) {
            size_t ceiling = static_cast<size_t>(std::ceil((length - l) / o_max));
            fscalar o = (length - l) / ceiling;

            Point x1 = edge.source();
            Point x2 = edge.source();
            Vector direction = unit_vector * l;
            Vector shift = unit_vector * o;

            // Ceiling is the number of segments to add
            for (size_t i = 0; i <= ceiling; ++i) {
                // x_2 <- x_1 translated l along *eit
                x2 = x1 + direction;

                // Add segment x1x2 as a node of g
                Node node{node_id++, Segment(x1, x2), &space};
                g[node] = std::vector<std::tuple<Node, Vector, sqlite3_int64>>{};

                // x_1 <- x_1 translated o along *eit
                x1 += shift;
            }
        }
    }
}

void add_layer(const HoledPolygon& w, Graph& g, fscalar l, fscalar o_max) {
    add_layer_helper(w.outer_boundary(), g, l, o_max, w);
    for (const auto& hole : w.holes()) {
        add_layer_helper(hole, g, l, o_max, w);
    }
}

// shoot_ray algorithm for checking safe actions
std::optional<Point> shoot_ray(
    const Point& source,
    const Vector& direction,
    const AABBTree& tree) {
    // Find all intersections of the ray with the polygon boundary
    Ray ray(source, direction);
    auto result = tree.first_intersection(ray, [&](const auto& intersection) {
        const Segment& boundary = *intersection;
        const auto hit = CGAL::intersection(ray, boundary);
        if (!hit) {
            return false;
        }

        const Point* ipoint = std::get_if<Point>(&(*hit));
        return ipoint != nullptr && CGAL::squared_distance(source, *ipoint) <= EPSILON_SQUARED;
    });

    if (!result.has_value()) {
        return std::nullopt;
    }

    const Point* ipoint = std::get_if<Point>(&(result->first));
    if (ipoint == nullptr) {
        return std::nullopt;
    }

    return *ipoint;
}

bool is_point_in_polygon(const Polygon& polygon, const Point& point) {
    if (polygon.has_on_bounded_side(point)) return true;
    
    // Boundary check
    for (const auto& edge : polygon.edges()) {
        fscalar edge_epsilon = EPSILON_SQUARED * std::max(1.0, edge.squared_length());
        // Ensure the point isn't exactly a vertex of the polygon
        if (CGAL::squared_distance(edge, point) < edge_epsilon) {
            return CGAL::squared_distance(edge.source(), point) > EPSILON_SQUARED
                && CGAL::squared_distance(edge.target(), point) > EPSILON_SQUARED;
        }
    }

    return false;
}

std::optional<std::pair<Point, Point>> projection_membership(
        const Segment& source, 
        const Segment& target, 
        const AABBTree& tree, 
        const HoledPolygon& w
        ) {
    std::optional<Point> p1 = shoot_ray(
        source.source(),
        Vector{source.source(), target.target()},
        tree);
    std::optional<Point> p2 = shoot_ray(
        source.target(),
        Vector{source.target(), target.source()},
        tree);
    fscalar membership_epsilon = EPSILON_SQUARED * std::max(1.0, target.squared_length());
    if (
            !p1.has_value()
            || !p2.has_value()
            || CGAL::squared_distance(target, *p1) >= membership_epsilon
            || CGAL::squared_distance(target, *p2) >= membership_epsilon
            ) {
        std::cout 
            << "Raycast failed, skipping" 
            << '\n';
        std::cout 
            << "p1 exists: " 
            << (p1.has_value() ? "true" : "false") 
            << '\n';
        std::cout 
            << "p2 exists: " 
            << (p2.has_value() ? "true" : "false") 
            << '\n';
        std::cout 
            << "p1 on target: "
            << (p1.has_value() && target.has_on(*p1) ? "true" : "false") 
            << '\n';
        std::cout 
            << "p2 on target: "
            << (p2.has_value() && target.has_on(*p2) ? "true" : "false") 
            << '\n';
        return std::nullopt;
    }

    // Check if the edges are wholly contained in w
    Point p1_midpoint = CGAL::midpoint(source.source(), *p1);
    Point p2_midpoint = CGAL::midpoint(source.target(), *p2);
    if (
            w.outer_boundary().has_on_unbounded_side(p1_midpoint)
            || w.outer_boundary().has_on_unbounded_side(p2_midpoint)
            ) {
        std::cout << "Midpoint of raycast is not in outer boundary, skipping" << '\n';
        return std::nullopt;
    }

    for (const auto& hole : w.holes()) {
        if (
                hole.has_on_bounded_side(p1_midpoint)
                || hole.has_on_bounded_side(p2_midpoint)
                ) {
            std::cout << "Midpoint of raycast is in a hole, skipping" << '\n';
            return std::nullopt;
        }
    }

    return std::make_pair(*p1, *p2);
}

// has_edge algorithm from Lewis's doctoral dissertation (Algorithm 4)
std::optional<Vector> has_edge(
        const HoledPolygon& w, 
        const Segment& source, 
        const Segment& target, 
        fscalar theta_max, 
        const AABBTree& tree
        ) {
    fscalar theta_max_radians = theta_max * boost::math::constants::pi<fscalar>() / 180;
    Transformation right_turn(
            CGAL::ROTATION, 
            std::sin(-theta_max_radians), 
            std::cos(-theta_max_radians)
            );
    Transformation left_turn(
            CGAL::ROTATION, 
            std::sin(theta_max_radians), 
            std::cos(theta_max_radians)
            );
    Vector d1 = Vector{source.source(), target.target()}.transform(right_turn);
    Vector d2 = Vector{source.target(), target.source()}.transform(left_turn);

    // Avoid division by zero, also, if this occurs, then the vector is
    // degenerate anyway
    const fscalar length_epsilon = EPSILON_SQUARED * std::max({1.0, d1.squared_length(), d2.squared_length()});
    if (d1.squared_length() <= length_epsilon || d2.squared_length() <= length_epsilon) {
        std::cout << "Degenerate transition vector, skipping" << '\n';
        return std::nullopt;
    }

    // A right turn is when the angle between two vectors is greater than pi radians
    if (CGAL::orientation(d1, d2) == CGAL::RIGHT_TURN) {
        std::cout << "Angle between vectors is pi or larger, skipping" << '\n';
        return std::nullopt;
    }

    // Compute p1 and p2 and check target membership
    auto maybe_projection = projection_membership(source, target, tree, w);
    if (!maybe_projection.has_value()) return std::nullopt;
    auto [p1, p2] = *maybe_projection;

    // Create a quadrilateral with source.source(), source.target(), p1, and p2
    boost::container::small_vector<Point, 4> quad_points{source.source(), source.target(), p2, p1};
    Polygon quadrilateral(quad_points.begin(), quad_points.end());

    // Check if any vertices of w are contained in the quadrilateral
    for (const auto& vertex : w.outer_boundary().vertices()) {
        if (is_point_in_polygon(quadrilateral, vertex)) {
            std::cout
                << "Vertex " << vertex
                << " of outer boundary is contained in quadrilateral, skipping"
                << '\n';
            return std::nullopt;
        }
    }
    for (const auto& hole : w.holes()) {
        for (const auto& vertex : hole.vertices()) {
            if (is_point_in_polygon(quadrilateral, vertex)) {
                std::cout
                    << "Vertex " << vertex
                    << " of hole is contained in quadrilateral, skipping"
                    << '\n';
                return std::nullopt;
            }
        }
    }

    // Return the mid-angle bisector of d1 and d2
    Line d1_line(source.source(), d1);
    Line d2_line(source.target(), d2);
    return CGAL::bisector(d1_line, d2_line).to_vector();
}

Graph construct_graph(
        const HoledPolygon& w,
        const std::vector<std::pair<fscalar, fscalar>>& parameters,
        fscalar theta_max,
        fscalar radius,
        Cache& cache) {

    Graph graph;
    ConfigurationSpace configuration_space = CGAL::create_interior_skeleton_and_offset_polygons_with_holes_2(radius, w); 
    // Add the nodes
    for (const auto& polygon : configuration_space) {
        for (const auto& [l, o_max] : parameters) {
            std::cout << "Adding layer with length " << l
                      << " and offset " << o_max << '\n';
            add_layer(*polygon, graph, l, o_max);
        }
    }

    // Add the edges
    // Construct an AABB tree for raycast queries
    std::vector<Segment> segments;
    for (const auto& polygon : configuration_space) {
        for (const auto& edge : polygon->outer_boundary().edges()) {
            segments.push_back(edge);
        }
        for (const auto& hole : polygon->holes()) {
            for (const auto& edge : hole.edges()) {
                segments.push_back(edge);
            }
        }
    }

    AABBTree tree(segments.begin(), segments.end());
    tree.build();
    
    for (auto& [node, edges] : graph) {
        for (const auto& [other_node, _] : graph) {
            if (node.parent_polygon() != other_node.parent_polygon()) {
                continue;
            }
            auto maybe_edge = has_edge(
                *node.parent_polygon(),
                node.segment(),
                other_node.segment(),
                theta_max,
                tree);

            if (!maybe_edge.has_value()) continue;

            std::cout
                << "Adding edge from node "
                << node.ID()
                << " to node "
                << other_node.ID()
                << '\n';
            sqlite3_int64 coverage_id = cache.insert_coverage_area(
                node.segment(),
                other_node.segment(),
                radius
                );
            edges.emplace_back(other_node, *maybe_edge, coverage_id);
        }
    }

    return graph;
}
