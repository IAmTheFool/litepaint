// Path smoothing: core/geometry/smoothing.hpp.

namespace
{
// Records what smoothPath asks the path to do.
struct PathLog
{
    enum class Op { Move, Line, Quad };
    struct Step
    {
        Op op;
        Point control; // Quad only
        Point to;
    };
    std::vector<Step> steps;

    void moveTo(Point p) { steps.push_back({Op::Move, Point{}, p}); }
    void lineTo(Point p) { steps.push_back({Op::Line, Point{}, p}); }
    void quadTo(Point c, Point p) { steps.push_back({Op::Quad, c, p}); }

    size_t count(Op op) const
    {
        size_t n = 0;
        for (const Step& s : steps)
            n += s.op == op ? 1 : 0;
        return n;
    }
};

PathLog smooth(const std::vector<Point>& pts)
{
    PathLog log;
    smoothPath(pts, log);
    return log;
}
} // namespace

TEST_CASE("smoothPath emits nothing for no points or a dot", "[smoothing]")
{
    REQUIRE(smooth({}).steps.empty());
    REQUIRE(smooth({Point{3, 4}}).steps.empty());
}

TEST_CASE("smoothPath of two points is one straight line", "[smoothing]")
{
    const PathLog log = smooth({Point{0, 0}, Point{10, 5}});
    REQUIRE(log.steps.size() == 2);
    REQUIRE(log.steps[0].op == PathLog::Op::Move);
    REQUIRE(log.steps[0].to.x == 0.0f);
    REQUIRE(log.steps[1].op == PathLog::Op::Line);
    REQUIRE(log.steps[1].to.x == 10.0f);
    REQUIRE(log.steps[1].to.y == 5.0f);
}

TEST_CASE("smoothPath of three points curves through the midpoint of the last two", "[smoothing]")
{
    const PathLog log = smooth({Point{0, 0}, Point{10, 0}, Point{10, 10}});
    // A turn of 90 degrees is a corner (limit 60): it stays sharp.
    REQUIRE(log.count(PathLog::Op::Quad) == 0);

    const PathLog gentle = smooth({Point{0, 0}, Point{10, 0}, Point{20, 5}}); // a turn of about 27 degrees
    REQUIRE(gentle.steps.size() == 3);
    REQUIRE(gentle.steps[1].op == PathLog::Op::Quad);
    REQUIRE(gentle.steps[1].control.x == 10.0f); // the sampled point is the control point
    REQUIRE(gentle.steps[1].control.y == 0.0f);
    REQUIRE(gentle.steps[1].to.x == 15.0f); // the midpoint of (10,0) and (20,5)
    REQUIRE(gentle.steps[1].to.y == 2.5f);
    REQUIRE(gentle.steps[2].op == PathLog::Op::Line);
    REQUIRE(gentle.steps[2].to.x == 20.0f);
}

TEST_CASE("smoothPath starts and ends exactly on the first and last point", "[smoothing]")
{
    const std::vector<Point> pts = {Point{1, 1}, Point{5, 2}, Point{9, 2}, Point{14, 4}, Point{20, 9}};
    const PathLog log = smooth(pts);
    REQUIRE(log.steps.front().op == PathLog::Op::Move);
    REQUIRE(log.steps.front().to.x == 1.0f);
    REQUIRE(log.steps.front().to.y == 1.0f);
    REQUIRE(log.steps.back().to.x == 20.0f);
    REQUIRE(log.steps.back().to.y == 9.0f);
}

TEST_CASE("smoothPath curves a gentle freehand stroke", "[smoothing]")
{
    std::vector<Point> pts;
    for (int i = 0; i <= 10; ++i)
        pts.push_back(Point{static_cast<float>(i * 8), 20.0f * std::sin(static_cast<float>(i) * 0.3f)});
    const PathLog log = smooth(pts);
    REQUIRE(log.count(PathLog::Op::Move) == 1);
    REQUIRE(log.count(PathLog::Op::Quad) == pts.size() - 2); // every interior point is a control point
    REQUIRE(log.count(PathLog::Op::Line) == 1);              // only the last step is straight
}

TEST_CASE("smoothPath keeps the corners of a rectangle sharp", "[smoothing]")
{
    const auto rect = shape::rectPoints(shape::Box{0, 0, 40, 20});
    const PathLog log = smooth(rect);
    REQUIRE(log.count(PathLog::Op::Quad) == 0);
    REQUIRE(log.count(PathLog::Op::Line) == rect.size() - 1);
    for (size_t i = 1; i < rect.size(); ++i) // it goes through every corner, in order
    {
        REQUIRE(log.steps[i].to.x == rect[i].x);
        REQUIRE(log.steps[i].to.y == rect[i].y);
    }
}

TEST_CASE("smoothPath smooths an ellipse outline and keeps it closed", "[smoothing]")
{
    const auto pts = shape::ellipsePoints(shape::Box{0, 0, 80, 40});
    const PathLog log = smooth(pts);
    REQUIRE(log.count(PathLog::Op::Quad) == pts.size() - 2); // no corner: the turns are about 6 degrees
    REQUIRE(log.steps.back().to.x == pts.back().x);
    REQUIRE(log.steps.back().to.y == pts.back().y);
    REQUIRE(pts.front().x == pts.back().x);
}

TEST_CASE("smoothPath keeps a deliberate sharp turn in a freehand stroke", "[smoothing]")
{
    // down a diagonal, then back up another: a V with a sharp point
    const std::vector<Point> pts = {Point{0, 0}, Point{10, 10}, Point{20, 20}, Point{30, 10}, Point{40, 0}};
    const PathLog log = smooth(pts);
    // the vertices at (10,10) and (30,10) are straight/gentle (curves); (20,20) turns 90 degrees (a line)
    REQUIRE(log.steps[1].op == PathLog::Op::Quad);
    REQUIRE(log.steps[2].op == PathLog::Op::Line);
    REQUIRE(log.steps[2].to.x == 20.0f);
    REQUIRE(log.steps[2].to.y == 20.0f);
    REQUIRE(log.steps[3].op == PathLog::Op::Quad);
}

TEST_CASE("smoothPath corner threshold: a 45 degree turn is smooth, 90 is sharp", "[smoothing]")
{
    const PathLog smoothTurn = smooth({Point{0, 0}, Point{10, 0}, Point{20, 10}, Point{30, 10}}); // 45 degrees
    REQUIRE(smoothTurn.steps[1].op == PathLog::Op::Quad);
    const PathLog sharpTurn = smooth({Point{0, 0}, Point{10, 0}, Point{10, 10}, Point{20, 10}});
    REQUIRE(sharpTurn.steps[1].op == PathLog::Op::Line);
}

TEST_CASE("smoothPath survives repeated points without NaN", "[smoothing]")
{
    const PathLog log = smooth({Point{5, 5}, Point{5, 5}, Point{5, 5}, Point{9, 9}});
    for (const auto& s : log.steps)
    {
        REQUIRE(std::isfinite(s.to.x));
        REQUIRE(std::isfinite(s.to.y));
        REQUIRE(std::isfinite(s.control.x));
    }
    REQUIRE(log.steps.back().to.x == 9.0f);
}

TEST_CASE("smoothPath never leaves the bounding box of the points", "[smoothing]")
{
    std::vector<Point> pts;
    for (int i = 0; i < 40; ++i)
        pts.push_back(Point{static_cast<float>(i) * 3.0f, 30.0f + 25.0f * std::sin(static_cast<float>(i) * 0.5f)});
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const Point& p : pts)
    {
        x0 = std::min(x0, p.x);
        y0 = std::min(y0, p.y);
        x1 = std::max(x1, p.x);
        y1 = std::max(y1, p.y);
    }
    for (const auto& s : smooth(pts).steps)
    {
        REQUIRE(s.to.x >= x0 - 0.001f);
        REQUIRE(s.to.x <= x1 + 0.001f);
        REQUIRE(s.to.y >= y0 - 0.001f);
        REQUIRE(s.to.y <= y1 + 0.001f);
    }
}

TEST_CASE("smoothPath does not change the stroke it reads", "[smoothing]")
{
    const std::vector<Point> pts = {Point{0, 0}, Point{4, 1}, Point{9, 3}, Point{15, 6}};
    const std::vector<Point> copy = pts;
    smooth(pts);
    REQUIRE(pts.size() == copy.size());
    for (size_t i = 0; i < pts.size(); ++i)
    {
        REQUIRE(pts[i].x == copy[i].x);
        REQUIRE(pts[i].y == copy[i].y);
    }
}

// ---- PathSmoother: the same path, one point at a time ----

namespace
{
bool sameStep(const PathLog::Step& a, const PathLog::Step& b)
{
    return a.op == b.op && a.to.x == b.to.x && a.to.y == b.to.y &&
           (a.op != PathLog::Op::Quad || (a.control.x == b.control.x && a.control.y == b.control.y));
}
} // namespace

TEST_CASE("PathSmoother gives exactly the steps smoothPath gives for the whole list", "[smoothing]")
{
    std::mt19937 rng(9);
    auto coord = [&] { return std::uniform_real_distribution<float>(-50.0f, 150.0f)(rng); };
    for (int n = 0; n < 300; ++n)
    {
        std::vector<Point> pts;
        const int count = std::uniform_int_distribution<int>(0, 25)(rng);
        for (int i = 0; i < count; ++i)
        {
            // Some repeated points and some sharp turns, as a pointer makes.
            if (i > 0 && rng() % 6 == 0)
                pts.push_back(pts.back());
            else
                pts.push_back(Point{coord(), coord()});
        }
        PathLog batch, inc;
        smoothPath(pts, batch);
        PathSmoother smoother;
        for (const Point& p : pts)
            smoother.add(p, inc);
        smoother.finish(inc);
        REQUIRE(inc.steps.size() == batch.steps.size());
        for (std::size_t i = 0; i < batch.steps.size(); ++i)
            REQUIRE(sameStep(inc.steps[i], batch.steps[i]));
    }
}

TEST_CASE("PathSmoother emits nothing for a single point, and a path only once there are two", "[smoothing]")
{
    PathLog log;
    PathSmoother s;
    s.add(Point{1, 1}, log);
    s.finish(log);
    REQUIRE(log.steps.empty());

    s.add(Point{1, 1}, log);
    REQUIRE(log.steps.empty());
    s.add(Point{5, 5}, log);
    REQUIRE(log.steps.size() == 1); // the move to the start
    REQUIRE(log.count(PathLog::Op::Move) == 1);
    s.finish(log);
    REQUIRE(log.steps.size() == 2);
    REQUIRE(log.steps.back().op == PathLog::Op::Line);
    REQUIRE(log.steps.back().to.x == 5.0f);
}

TEST_CASE("PathSmoother runs one step behind the pointer until finish", "[smoothing]")
{
    PathLog log;
    PathSmoother s;
    s.add(Point{0, 0}, log);
    s.add(Point{10, 0}, log);
    const std::size_t afterTwo = log.steps.size();
    s.add(Point{20, 5}, log); // now the vertex at (10, 0) has both neighbors: it is drawn
    REQUIRE(log.steps.size() == afterTwo + 1);
    REQUIRE(log.steps.back().op == PathLog::Op::Quad);
    REQUIRE(log.steps.back().to.x == 15.0f); // the midpoint of the last two points
    s.finish(log);
    REQUIRE(log.steps.back().op == PathLog::Op::Line);
    REQUIRE(log.steps.back().to.x == 20.0f);
}

TEST_CASE("PathSmoother can be reused after finish or reset", "[smoothing]")
{
    PathLog a, b;
    PathSmoother s;
    for (Point p : {Point{0, 0}, Point{10, 0}, Point{20, 10}})
        s.add(p, a);
    s.finish(a);
    for (Point p : {Point{0, 0}, Point{10, 0}, Point{20, 10}})
        s.add(p, b);
    s.finish(b);
    REQUIRE(a.steps.size() == b.steps.size());

    PathLog c;
    s.add(Point{3, 3}, c);
    s.reset();
    REQUIRE(s.count() == 0);
    s.add(Point{3, 3}, c);
    s.finish(c);
    REQUIRE(c.steps.empty());
}
