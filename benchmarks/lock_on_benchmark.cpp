// J-018: Lock-on target selection & spatial filtering benchmark.
// Compares insertion_sort vs merge_sort (for LockOnList) and linear range scan vs Designar::QuadTree
// at 8 (expected active enemies), 80 (10x), and 400 targets on the XZ plane.
#include <iostream>

#include <array.hpp>
#include <now.hpp>
#include <point2D.hpp>
#include <quadtree.hpp>
#include <sort.hpp>

#include <core/combat/lock_on.hpp>

static constexpr int SAMPLES = 101;
static constexpr int RUNS_PER_SAMPLE = 500;

template <class Run>
static double median_ns(Run run)
{
  Designar::DynArray<double> samples;
  Designar::Now now(Designar::Now::Precision::NANOSECONDS);
  for (int s = 0; s < SAMPLES; ++s)
  {
    now.start();
    for (int i = 0; i < RUNS_PER_SAMPLE; ++i)
      run(i);
    samples.append(now.elapsed() / RUNS_PER_SAMPLE);
  }
  Designar::insertion_sort(samples);
  return samples[SAMPLES / 2];
}

static void measure_lock_on(int n)
{
  Designar::DynArray<LockCandidate> base;
  Designar::DynArray<Designar::Point2D> pts;
  Designar::QuadTree<Designar::Point2D> qt(Designar::QuadBoundary<Designar::Point2D>(Designar::Point2D(0.0, 0.0), 100.0));

  for (int i = 0; i < n; ++i)
  {
    const double x = static_cast<double>(((i * 53) % 180) - 90);
    const double z = static_cast<double>(((i * 97) % 180) - 90);
    const float dist_sq = static_cast<float>(x * x + z * z);
    const float side = static_cast<float>(((i * 19) % 200) - 100) * 0.01f;
    base.append(LockCandidate{i, dist_sq, side});
    const Designar::Point2D p(x, z);
    pts.append(p);
    qt.insert(p);
  }

  auto by_dist = [](const LockCandidate & a, const LockCandidate & b) { return a.distance < b.distance; };
  int sink = 0;

  const double ins_ns = median_ns([&](int) {
    Designar::DynArray<LockCandidate> copy(base);
    Designar::insertion_sort(copy, static_cast<Designar::int_t>(copy.size()), by_dist);
    sink += copy[0].id;
  });

  const double merge_ns = median_ns([&](int) {
    Designar::DynArray<LockCandidate> copy(base);
    Designar::merge_sort(copy, by_dist);
    sink += copy[0].id;
  });

  const Designar::QuadBoundary<Designar::Point2D> query_box(Designar::Point2D(0.0, 0.0), 12.0);
  Designar::DynArray<Designar::Point2D> qt_found;

  const double linear_range_ns = median_ns([&](int) {
    int inside = 0;
    for (Designar::nat_t i = 0; i < pts.size(); ++i)
    {
      const double x = pts[i].get_x();
      const double z = pts[i].get_y();
      if (x * x + z * z <= 144.0)
        ++inside;
    }
    sink += inside;
  });

  const double quadtree_ns = median_ns([&](int) {
    qt_found.clear();
    qt.query_range(query_box, qt_found);
    sink += static_cast<int>(qt_found.size());
  });

  std::cout << n << " targets, ns/op: insertion_sort " << ins_ns
            << ", merge_sort " << merge_ns
            << " | range query: linear " << linear_range_ns
            << ", QuadTree " << quadtree_ns
            << " (" << (sink & 1) << ")\n";
}

int main()
{
  measure_lock_on(8);
  measure_lock_on(80);
  measure_lock_on(400);
  return 0;
}
