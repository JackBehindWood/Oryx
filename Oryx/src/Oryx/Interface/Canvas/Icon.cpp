#include "oxpch.h"
#include "Oryx/Interface/Canvas/Icon.h"

namespace oryx
{

void draw_icon(DrawList& list, const Rect& box, Icon icon, const Colour& colour, float size, float thickness)
{
    const float side = size > 0.0f ? size : math::min(box.size[0], box.size[1]) * 0.5f;
    if (icon == Icon::None || side <= 0.0f)
    {
        return;
    }
    const float x = box.min[0] + box.size[0] * 0.5f;
    const float y = box.min[1] + box.size[1] * 0.5f;
    const float half = side * 0.5f;
    const float quarter = side * 0.25f;
    const auto stroke = [&](float x0, float y0, float x1, float y1) { list.add_line({ x + x0, y + y0 }, { x + x1, y + y1 }, thickness, colour); };
    switch (icon)
    {
        case Icon::None: break;
        case Icon::ChevronRight:
            stroke(-quarter, -half, quarter, 0.0f);
            stroke(quarter, 0.0f, -quarter, half);
            break;
        case Icon::ChevronLeft:
            stroke(quarter, -half, -quarter, 0.0f);
            stroke(-quarter, 0.0f, quarter, half);
            break;
        case Icon::ChevronDown:
            stroke(-half, -quarter, 0.0f, quarter);
            stroke(0.0f, quarter, half, -quarter);
            break;
        case Icon::ChevronUp:
            stroke(-half, quarter, 0.0f, -quarter);
            stroke(0.0f, -quarter, half, quarter);
            break;
        case Icon::Cross:
            stroke(-half * 0.8f, -half * 0.8f, half * 0.8f, half * 0.8f);
            stroke(-half * 0.8f, half * 0.8f, half * 0.8f, -half * 0.8f);
            break;
        case Icon::Plus:
            stroke(-half, 0.0f, half, 0.0f);
            stroke(0.0f, -half, 0.0f, half);
            break;
        case Icon::Minus: stroke(-half, 0.0f, half, 0.0f); break;
        case Icon::Check:
            stroke(-half, 0.0f, -quarter * 0.5f, quarter);
            stroke(-quarter * 0.5f, quarter, half, -quarter);
            break;
        case Icon::Pin:
            stroke(-half * 0.6f, -half, half * 0.6f, -half);
            stroke(-half * 0.35f, -half, -half * 0.35f, 0.0f);
            stroke(half * 0.35f, -half, half * 0.35f, 0.0f);
            stroke(-half * 0.6f, 0.0f, half * 0.6f, 0.0f);
            stroke(0.0f, 0.0f, 0.0f, half);
            break;
        case Icon::Heat:
            stroke(-half * 0.7f, half, -half * 0.7f, quarter);
            stroke(0.0f, half, 0.0f, -quarter);
            stroke(half * 0.7f, half, half * 0.7f, -half);
            break;
        case Icon::Values:
            stroke(-half * 0.6f, -half * 0.5f, half * 0.6f, -half * 0.5f);
            stroke(0.0f, -half, 0.0f, 0.0f);
            stroke(-half * 0.6f, half * 0.55f, half * 0.6f, half * 0.55f);
            break;
        case Icon::Terminal:
            stroke(-half, -quarter, -quarter * 0.2f, 0.0f);
            stroke(-quarter * 0.2f, 0.0f, -half, quarter);
            stroke(quarter * 0.4f, half * 0.6f, half, half * 0.6f);
            break;
        case Icon::Play:
            stroke(-quarter, -half, -quarter, half);
            stroke(-quarter, -half, half, 0.0f);
            stroke(-quarter, half, half, 0.0f);
            break;
        case Icon::Pause:
            stroke(-quarter * 0.9f, -half, -quarter * 0.9f, half);
            stroke(quarter * 0.9f, -half, quarter * 0.9f, half);
            break;
        case Icon::SkipStart:
            stroke(-half * 0.8f, -half, -half * 0.8f, half);
            stroke(half * 0.8f, -half, -half * 0.3f, 0.0f);
            stroke(-half * 0.3f, 0.0f, half * 0.8f, half);
            break;
        case Icon::SkipEnd:
            stroke(half * 0.8f, -half, half * 0.8f, half);
            stroke(-half * 0.8f, -half, half * 0.3f, 0.0f);
            stroke(half * 0.3f, 0.0f, -half * 0.8f, half);
            break;
        case Icon::DoubleLeft:
            for (const float shift : { -quarter * 0.9f, quarter * 0.9f })
            {
                stroke(quarter * 0.6f + shift, -half, -quarter * 0.6f + shift, 0.0f);
                stroke(-quarter * 0.6f + shift, 0.0f, quarter * 0.6f + shift, half);
            }
            break;
        case Icon::DoubleRight:
            for (const float shift : { -quarter * 0.9f, quarter * 0.9f })
            {
                stroke(-quarter * 0.6f + shift, -half, quarter * 0.6f + shift, 0.0f);
                stroke(quarter * 0.6f + shift, 0.0f, -quarter * 0.6f + shift, half);
            }
            break;
        case Icon::Target:
        {
            constexpr uint32_t k_ring_segments = 14;
            const float ring = half * 0.85f;
            for (uint32_t i = 0; i < k_ring_segments; ++i)
            {
                const float a0 = 2.0f * math::PI<float> * static_cast<float>(i) / k_ring_segments;
                const float a1 = 2.0f * math::PI<float> * static_cast<float>(i + 1) / k_ring_segments;
                stroke(ring * std::cos(a0), ring * std::sin(a0), ring * std::cos(a1), ring * std::sin(a1));
            }
            stroke(-thickness * 0.4f, 0.0f, thickness * 0.4f, 0.0f);
            break;
        }
        case Icon::Search:
        {
            constexpr uint32_t k_segments = 12;
            const float radius = half * 0.7f;
            const float cx = -half * 0.2f;
            const float cy = -half * 0.2f;
            for (uint32_t i = 0; i < k_segments; ++i)
            {
                const float a0 = 2.0f * math::PI<float> * static_cast<float>(i) / k_segments;
                const float a1 = 2.0f * math::PI<float> * static_cast<float>(i + 1) / k_segments;
                stroke(cx + radius * std::cos(a0), cy + radius * std::sin(a0), cx + radius * std::cos(a1), cy + radius * std::sin(a1));
            }
            stroke(cx + radius * 0.71f, cy + radius * 0.71f, half, half);
            break;
        }
    }
}

} // namespace oryx
