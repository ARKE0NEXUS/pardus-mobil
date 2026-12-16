// Zero-dependency SVG path (`d` attribute) parser: supports M L H V C S Q T A Z
// (absolute uppercase, relative lowercase, repeated parameter tuples). Quadratic curves
// and elliptical arcs are converted into cubic Bezier segments so rendering stays uniform.
#pragma once

#include <string>
#include <vector>

namespace shell::svg {

struct Point {
    double x = 0.0;
    double y = 0.0;
};

struct Segment {
    enum Type { Move, Line, Curve, Close };
    Type type = Move;
    Point a;  // Target point for Move/Line; control point 1 for Curve
    Point b;  // Control point 2 for Curve
    Point c;  // End point for Curve
};

// Parses `d` and returns segments, or an empty vector if syntax is invalid.
std::vector<Segment> parse(const std::string &d);

}  // namespace shell::svg
