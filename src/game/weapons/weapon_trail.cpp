#include "weapon_trail.hpp"

#include <game/common/safe_guard.hpp>

using namespace godot;

void WeaponTrail::_ready()
{
  ribbon.instantiate();
  set_mesh(ribbon);
}

void WeaponTrail::add_sample(const Vector3 & base, const Vector3 & tip)
{
  N58::safe_call("WeaponTrail::add_sample", [&]() {
    if (samples.is_full())
      samples.pop_back();
    samples.push_front(Sample{base, tip, 0.f});
  });
}

void WeaponTrail::_process(double delta)
{
  N58::safe_call("WeaponTrail::_process", [&]() {
    const float dt = static_cast<float>(delta);
    const Designar::nat_t n = samples.size();
    for (Designar::nat_t i = 0; i < n; ++i)
    {
      Sample s = samples.pop_front();
      s.age += dt;
      samples.push_back(s);
    }

    while (!samples.is_empty() && samples.back().age >= LIFETIME)
      samples.pop_back();

    ribbon->clear_surfaces();
    const Designar::nat_t live = samples.size();
    if (live < 2)
      return;

    // Collect the contiguous slice of the current swing (stop at any gap > MAX_GAP),
    // preserving exact deque order by rotating all `live` items back into place.
    Sample slice[SAMPLES];
    Designar::nat_t count = 0;
    bool broken = false;
    for (Designar::nat_t i = 0; i < live; ++i)
    {
      Sample s = samples.pop_front();
      if (!broken)
      {
        if (count > 0 && s.age - slice[count - 1].age > MAX_GAP)
          broken = true;
        else
          slice[count++] = s;
      }
      samples.push_back(s);
    }

    if (count < 2)
      return;

    ribbon->surface_begin(Mesh::PRIMITIVE_TRIANGLE_STRIP);
    for (Designar::nat_t i = 0; i < count; ++i)
    {
      const Sample & sample = slice[i];
      const float life = 1.f - sample.age / LIFETIME;
      ribbon->surface_set_color(Color(tint.r, tint.g, tint.b, life * life * tint.a));
      ribbon->surface_add_vertex(sample.base);
      ribbon->surface_add_vertex(sample.tip);
    }
    ribbon->surface_end();
  });
}
