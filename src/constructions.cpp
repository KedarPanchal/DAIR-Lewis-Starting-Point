#include "constructions.hpp"

#include <iomanip>
#include <iostream>

#include <CGAL/Kernel/global_functions_2.h>
#include <CGAL/utils.h>
#include <boost/container/small_vector.hpp>

// Code to build the edges of a stadium polygon
boost::container::small_vector<Curve, 4> build_standard_stadium(
    const EPoint& source_center,
    const EPoint& target_center,
    const escalar& radius,
    const EVector& direction) {
    CGAL::Circle_2<EKernel> source_circle(
        source_center, radius * radius, CGAL::COUNTERCLOCKWISE);
    CGAL::Circle_2<EKernel> target_circle(
        target_center, radius * radius, CGAL::COUNTERCLOCKWISE);

    // Construct the 4 points needed to construct the rectangle
    EPoint source1 = source_center + direction.perpendicular(CGAL::CLOCKWISE);
    EPoint source2 = source_center + direction.perpendicular(CGAL::COUNTERCLOCKWISE);
    EPoint target1 = target_center + direction.perpendicular(CGAL::COUNTERCLOCKWISE);
    EPoint target2 = target_center + direction.perpendicular(CGAL::CLOCKWISE);
    std::cout << "Stadium points: " << std::setprecision(17)
        << source1 << ", " << source2 << ", " << target1 << ", " << target2 
        << '\n';

    // If both points are a source or target, construct an arc in
    // counterclockwise order, otherwise construct a line segment
    boost::container::small_vector<Curve, 4> curves;
    curves.emplace_back(target_circle, convert_point<Curve::Point_2>(target2), convert_point<Curve::Point_2>(target1));
    curves.emplace_back(target1, source2);
    curves.emplace_back(source_circle, convert_point<Curve::Point_2>(source2), convert_point<Curve::Point_2>(source1));
    curves.emplace_back(source1, target2);

    return curves;
}

boost::container::small_vector<Curve, 4> build_circular_stadium(
    const EPoint& center,
    const escalar& radius) {
    CGAL::Circle_2<EKernel> circle(
        center, radius * radius, CGAL::COUNTERCLOCKWISE);
    return {Curve(circle)};
}

void assign_normals(const EPoint& point, const EPolygon& polygon, std::optional<EVector>& n1, std::optional<EVector>& n2) {
    for (const auto& edge : polygon.edges()) {
        escalar membership_epsilon = EXACT_EPSILON_SQUARED * CGAL::max(escalar(1), edge.squared_length());
        if (CGAL::squared_distance(point, edge) >= membership_epsilon) {
            continue;
        }
        if (!n1.has_value()) {
            n1 = edge.to_vector().perpendicular(CGAL::COUNTERCLOCKWISE);
            n1 = *n1 / CGAL::sqrt(n1->squared_length());
        } else if (!n2.has_value()) {
            n2 = edge.to_vector().perpendicular(CGAL::COUNTERCLOCKWISE);
            n2 = *n2 / CGAL::sqrt(n2->squared_length());
        } else {
            std::cerr << "Point is contained in more than 2 edges of wall space, cannot compute circle center" << '\n';
            throw std::runtime_error("Point is contained in more than 2 edges of wall space, cannot compute circle center");
        }
    }
}

std::optional<EVector> is_reflex_point(const EPoint& point, const EVector& n1, const EVector& n2, const ESegment& point_segment) {
    const EVector& segment_vector = point_segment.to_vector();
    
    // The normal to the point has a dot product of 0 with the segment
    bool n1_normal_to_point = CGAL::abs(CGAL::scalar_product(n1, segment_vector)) < CGAL::abs(CGAL::scalar_product(n2, segment_vector));
    const EVector& point_normal = n1_normal_to_point ? n1 : n2;
    const EVector& other_normal = n1_normal_to_point ? n2 : n1;
    
    // If at a source, the segment is leaving the vertex
    bool at_source = CGAL::squared_distance(point, point_segment.source()) < CGAL::squared_distance(point, point_segment.target());
    const EVector& incoming = at_source ? other_normal : point_normal;
    const EVector& outgoing = at_source ? point_normal : other_normal;
    
    // If concave, the outgoing vector is a right turn from the incoming vector
    if (CGAL::orientation(incoming, outgoing) == CGAL::RIGHT_TURN) {
        return point_normal;
    }
    return std::nullopt;
}

EPoint circle_center(const EPoint& point, const EHoledPolygon& wall_space, const escalar& radius, const ESegment& point_segment) {
    std::optional<EVector> n1 = std::nullopt;
    std::optional<EVector> n2 = std::nullopt;
    assign_normals(point, wall_space.outer_boundary(), n1, n2);

    for (const auto& hole : wall_space.holes()) {
        assign_normals(point, hole, n1, n2);
    }

    if (!n1.has_value()) {
        std::cerr << "Point is not found in any edges of wall space, cannot compute circle center" << '\n';
        throw std::runtime_error("Point is contained in less than 2 edges of wall space, cannot compute circle center");
    }
    if (!n2.has_value()) {
        n2 = n1;
    }
    // Reflex points just go in by normal
    auto maybe_reflex = is_reflex_point(point, *n1, *n2, point_segment);
    if (maybe_reflex.has_value()) {
        n1 = *maybe_reflex;
        n2 = *maybe_reflex;
    }
    EPoint center = point + radius * (*n1 + *n2) / (1 + CGAL::scalar_product(*n1, *n2));
    return center;
}

CurvedPolygon build_stadium(
    const Point& source,
    const Point& target,
    const ESegment& source_segment,
    const ESegment& target_segment,
    const fscalar& radius,
    const EHoledPolygon& wall_space) {
    std::cout << "Source: " << source
                            << ", Target: " << target
                            << ", Radius: " << radius << '\n';

    // The circle centers are radius distance along the vector from source
    // to target, in both directions
    EPoint e_source = convert_point<EPoint>(source);
    EPoint e_target = convert_point<EPoint>(target);
    escalar e_radius = convert<escalar>(radius);
    EPoint source_center = circle_center(e_source, wall_space, e_radius, source_segment);
    EPoint target_center = circle_center(e_target, wall_space, e_radius, target_segment);

    boost::container::small_vector<Curve, 4> curves;
    if (source_center == target_center) {
        std::cout << "Source and target centers are close, building circular stadium." << '\n';
        curves = build_circular_stadium(source_center, e_radius);
    } else {
        std::cout << "Building standard stadium." << '\n';
        EVector direction{source_center, target_center};
        direction = direction / CGAL::sqrt(direction.squared_length()) * e_radius;
        curves = build_standard_stadium(source_center, target_center, e_radius, direction);
    }
    CGAL::Arrangement_2<CurvedTraits> arr;
    CGAL::insert(arr, curves.begin(), curves.end());

    // Find first bounded face in the arrangement and extract its boundary
    // edges to construct a CurvedPolygon
    CGAL::Arrangement_2<CurvedTraits>::Face_const_iterator face = arr.unbounded_face();
    for (face = arr.faces_begin(); face != arr.faces_end(); ++face) {
        if (!face->is_unbounded()) {
            break;
        }
    }
    boost::container::small_vector<CurvedTraits::X_monotone_curve_2, 4>
        stadium_edges;
    CGAL::Arrangement_2<CurvedTraits>::Ccb_halfedge_const_circulator circ =
        face->outer_ccb();
    CGAL::Arrangement_2<CurvedTraits>::Ccb_halfedge_const_circulator start =
        circ;
    do {
        stadium_edges.push_back(circ->curve());
    } while (++circ != start);

    return CurvedPolygon(stadium_edges.begin(), stadium_edges.end());
}

PolygonSet compute_coverage(
    const Segment& source,
    const Segment& target,
    const fscalar& radius,
    const EHoledPolygon& wall_space) {
    ESegment e_source = convert_segment<ESegment>(source);
    ESegment e_target = convert_segment<ESegment>(target);
    auto stadium1 = build_stadium(source.source(), target.target(), e_source, e_target, radius, wall_space);
    auto stadium2 = build_stadium(source.target(), target.source(), e_source, e_target, radius, wall_space);

    PolygonSet coverage{std::move(stadium1)};
    coverage.intersection(std::move(stadium2));
    return coverage;
}


