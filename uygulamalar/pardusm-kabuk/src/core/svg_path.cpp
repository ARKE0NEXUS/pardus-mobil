#include "core/svg_path.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>

namespace shell::svg {

namespace {

constexpr double PI = 3.14159265358979323846;

class Reader
{
public:
    explicit Reader(const std::string &d) : data_(d) {}

    void skip_separators()
    {
        while (pos_ < data_.size() && (std::isspace(static_cast<unsigned char>(data_[pos_])) || data_[pos_] == ','))
            ++pos_;
    }

    bool at_end()
    {
        skip_separators();
        return pos_ >= data_.size();
    }

    bool has_command()
    {
        skip_separators();
        return pos_ < data_.size() && std::isalpha(static_cast<unsigned char>(data_[pos_])) && data_[pos_] != 'e'
               && data_[pos_] != 'E';
    }

    char read_command() { return data_[pos_++]; }

    std::optional<double> read_number()
    {
        skip_separators();
        const std::size_t start = pos_;
        if (pos_ < data_.size() && (data_[pos_] == '+' || data_[pos_] == '-'))
            ++pos_;
        bool has_digit = false;
        bool has_dot = false;
        while (pos_ < data_.size()) {
            const char ch = data_[pos_];
            if (std::isdigit(static_cast<unsigned char>(ch))) {
                has_digit = true;
            } else if (ch == '.' && !has_dot) {
                has_dot = true;
            } else {
                break;
            }
            ++pos_;
        }
        if (!has_digit) {
            pos_ = start;
            return std::nullopt;
        }
        if (pos_ < data_.size() && (data_[pos_] == 'e' || data_[pos_] == 'E')) {
            std::size_t j = pos_ + 1;
            if (j < data_.size() && (data_[j] == '+' || data_[j] == '-'))
                ++j;
            if (j < data_.size() && std::isdigit(static_cast<unsigned char>(data_[j]))) {
                while (j < data_.size() && std::isdigit(static_cast<unsigned char>(data_[j])))
                    ++j;
                pos_ = j;
            }
        }
        // Locale-independent float parsing (`from_chars` does not accept leading '+')
        const std::size_t num_start = (data_[start] == '+') ? start + 1 : start;
        double value = 0.0;
        const auto [end_ptr, err] = std::from_chars(data_.data() + num_start, data_.data() + pos_, value);
        if (err != std::errc{} || end_ptr != data_.data() + pos_) {
            pos_ = start;
            return std::nullopt;
        }
        return value;
    }

    std::optional<bool> read_flag()
    {
        skip_separators();
        if (pos_ < data_.size() && (data_[pos_] == '0' || data_[pos_] == '1'))
            return data_[pos_++] == '1';
        return std::nullopt;
    }

private:
    const std::string &data_;
    std::size_t pos_ = 0;
};

double vector_angle(double ux, double uy, double vx, double vy)
{
    return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
}

void append_elliptical_arc(const Point &p0, double rx, double ry, double angle_deg, bool large_arc, bool sweep,
                           const Point &p1, std::vector<Segment> &out)
{
    if (p0.x == p1.x && p0.y == p1.y)
        return;
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx == 0.0 || ry == 0.0) {
        out.push_back({Segment::Line, p1, {}, {}});
        return;
    }
    const double phi = angle_deg * PI / 180.0;
    const double cs = std::cos(phi);
    const double sn = std::sin(phi);
    const double dx2 = (p0.x - p1.x) / 2.0;
    const double dy2 = (p0.y - p1.y) / 2.0;
    const double x1 = cs * dx2 + sn * dy2;
    const double y1 = -sn * dx2 + cs * dy2;
    const double lambda = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
    if (lambda > 1.0) {
        rx *= std::sqrt(lambda);
        ry *= std::sqrt(lambda);
    }
    const double num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const double den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    double factor = (den == 0.0) ? 0.0 : std::sqrt(std::max(0.0, num / den));
    if (large_arc == sweep)
        factor = -factor;
    const double cxp = factor * rx * y1 / ry;
    const double cyp = -factor * ry * x1 / rx;
    const double cx = cs * cxp - sn * cyp + (p0.x + p1.x) / 2.0;
    const double cy = sn * cxp + cs * cyp + (p0.y + p1.y) / 2.0;

    const double theta1 = vector_angle(1.0, 0.0, (x1 - cxp) / rx, (y1 - cyp) / ry);
    double dtheta = vector_angle((x1 - cxp) / rx, (y1 - cyp) / ry, (-x1 - cxp) / rx, (-y1 - cyp) / ry);
    if (!sweep && dtheta > 0)
        dtheta -= 2.0 * PI;
    else if (sweep && dtheta < 0)
        dtheta += 2.0 * PI;

    const int count = std::max(1, static_cast<int>(std::ceil(std::abs(dtheta) / (PI / 2.0) - 1e-9)));
    const double delta = dtheta / count;
    const double tangent = 4.0 / 3.0 * std::tan(delta / 4.0);
    auto map_point = [&](double x, double y) {
        return Point{cx + rx * x * cs - ry * y * sn, cy + rx * x * sn + ry * y * cs};
    };
    for (int i = 0; i < count; ++i) {
        const double a1 = theta1 + i * delta;
        const double a2 = a1 + delta;
        const Point c1 = map_point(std::cos(a1) - tangent * std::sin(a1), std::sin(a1) + tangent * std::cos(a1));
        const Point c2 = map_point(std::cos(a2) + tangent * std::sin(a2), std::sin(a2) - tangent * std::cos(a2));
        const Point end = (i == count - 1) ? p1 : map_point(std::cos(a2), std::sin(a2));
        out.push_back({Segment::Curve, c1, c2, end});
    }
}

}  // namespace

std::vector<Segment> parse(const std::string &d)
{
    std::vector<Segment> out;
    Reader reader(d);
    Point cur{};
    Point subpath_start{};
    Point last_ctrl{};
    char prev_cmd = 0;
    char cmd = 0;

    while (!reader.at_end()) {
        if (reader.has_command())
            cmd = reader.read_command();
        else if (cmd == 0)
            return {};

        const bool relative = std::islower(static_cast<unsigned char>(cmd));
        const double ox = relative ? cur.x : 0.0;
        const double oy = relative ? cur.y : 0.0;
        auto read_point = [&](Point &pt) {
            const auto x = reader.read_number();
            const auto y = reader.read_number();
            if (!x || !y)
                return false;
            pt = {*x + ox, *y + oy};
            return true;
        };

        const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));
        switch (upper) {
        case 'M': {
            Point pt;
            if (!read_point(pt))
                return {};
            out.push_back({Segment::Move, pt, {}, {}});
            cur = subpath_start = pt;
            cmd = relative ? 'l' : 'L';
            break;
        }
        case 'L': {
            Point pt;
            if (!read_point(pt))
                return {};
            out.push_back({Segment::Line, pt, {}, {}});
            cur = pt;
            break;
        }
        case 'H': {
            const auto x = reader.read_number();
            if (!x)
                return {};
            cur.x = *x + ox;
            out.push_back({Segment::Line, cur, {}, {}});
            break;
        }
        case 'V': {
            const auto y = reader.read_number();
            if (!y)
                return {};
            cur.y = *y + oy;
            out.push_back({Segment::Line, cur, {}, {}});
            break;
        }
        case 'C': {
            Point c1, c2, end;
            if (!read_point(c1) || !read_point(c2) || !read_point(end))
                return {};
            out.push_back({Segment::Curve, c1, c2, end});
            last_ctrl = c2;
            cur = end;
            break;
        }
        case 'S': {
            Point c2, end;
            if (!read_point(c2) || !read_point(end))
                return {};
            const bool reflect = prev_cmd == 'C' || prev_cmd == 'S';
            const Point c1 = reflect ? Point{2.0 * cur.x - last_ctrl.x, 2.0 * cur.y - last_ctrl.y} : cur;
            out.push_back({Segment::Curve, c1, c2, end});
            last_ctrl = c2;
            cur = end;
            break;
        }
        case 'Q':
        case 'T': {
            Point quad, end;
            if (upper == 'Q') {
                if (!read_point(quad) || !read_point(end))
                    return {};
            } else {
                if (!read_point(end))
                    return {};
                const bool reflect = prev_cmd == 'Q' || prev_cmd == 'T';
                quad = reflect ? Point{2.0 * cur.x - last_ctrl.x, 2.0 * cur.y - last_ctrl.y} : cur;
            }
            out.push_back({Segment::Curve,
                           {cur.x + 2.0 / 3.0 * (quad.x - cur.x), cur.y + 2.0 / 3.0 * (quad.y - cur.y)},
                           {end.x + 2.0 / 3.0 * (quad.x - end.x), end.y + 2.0 / 3.0 * (quad.y - end.y)},
                           end});
            last_ctrl = quad;
            cur = end;
            break;
        }
        case 'A': {
            const auto rx = reader.read_number();
            const auto ry = reader.read_number();
            const auto rot = reader.read_number();
            const auto large_arc = reader.read_flag();
            const auto sweep = reader.read_flag();
            Point end;
            if (!rx || !ry || !rot || !large_arc || !sweep || !read_point(end))
                return {};
            append_elliptical_arc(cur, *rx, *ry, *rot, *large_arc, *sweep, end, out);
            cur = end;
            break;
        }
        case 'Z':
            out.push_back({Segment::Close, {}, {}, {}});
            cur = subpath_start;
            cmd = 0;
            break;
        default:
            return {};
        }
        prev_cmd = upper;
    }
    return out;
}

}  // namespace shell::svg
