#include "zioop/gui/render/effects/history_trail.hpp"

#include <raymath.h>
#include <rlgl.h>

#include "zioop/gui/ui/theme.hpp"

import std;


namespace gui::render {
    namespace {
        constexpr std::size_t MaxCells = 24;
        constexpr float DotSpacing = 0.2f;

        class OverlayScope {
        public:
            OverlayScope() {
                rlDrawRenderBatchActive();
                rlDisableDepthTest();
                rlDisableBackfaceCulling();
            }

            OverlayScope(const OverlayScope &) = delete;

            OverlayScope &operator=(const OverlayScope &) = delete;

            ~OverlayScope() {
                rlDrawRenderBatchActive();
                rlEnableBackfaceCulling();
                rlEnableDepthTest();
            }
        };

        Vector3 onGround(const FrameView &view, const float x, const float z) {
            return {x, view.terrain.heightAt(x, z) + 0.05f, z};
        }

        std::vector<Vector2> visitedCells(const std::span<const scene::ActionView> path) {
            std::vector<Vector2> cells;
            for (const auto &action: path | std::views::reverse) {
                const Vector2 cell{
                    static_cast<float>(action.x) * zioop::CellSize, static_cast<float>(action.y) * zioop::CellSize
                };
                if (cells.empty() || cells.back().x != cell.x || cells.back().y != cell.y) {
                    cells.push_back(cell);
                }
                if (cells.size() == MaxCells) {
                    break;
                }
            }
            std::ranges::reverse(cells);
            return cells;
        }

        void drawCell(const FrameView &view, const Vector2 cell, const Color color) {
            constexpr int steps = 6;
            constexpr float size = zioop::CellSize / steps;
            const float left = cell.x - zioop::CellSize / 2;
            const float top = cell.y - zioop::CellSize / 2;
            const auto point = [&](const int x, const int z) {
                return onGround(view, left + static_cast<float>(x) * size, top + static_cast<float>(z) * size);
            };
            const float pulse = 0.5f + 0.5f * std::sin(view.elapsed * 4.0f);

            for (int x = 0; x < steps; ++x) {
                for (int z = 0; z < steps; ++z) {
                    const Color fill = Fade(color, 0.35f + 0.2f * pulse);
                    DrawTriangle3D(point(x, z), point(x, z + 1), point(x + 1, z), fill);
                    DrawTriangle3D(point(x + 1, z), point(x, z + 1), point(x + 1, z + 1), fill);
                }
            }
            for (int i = 0; i < steps; ++i) {
                const std::pair<Vector3, Vector3> edges[] = {
                    {point(i, 0), point(i + 1, 0)}, {point(i, steps), point(i + 1, steps)},
                    {point(0, i), point(0, i + 1)}, {point(steps, i), point(steps, i + 1)}
                };
                for (const auto &[from, to]: edges) {
                    DrawCylinderEx(from, to, 0.018f, 0.018f, 5, WHITE);
                }
            }
        }
    }

    void drawHistoryTrail(const FrameView &view, const std::span<const scene::ActionView> path, const Color color) {
        const auto cells = visitedCells(path);
        if (cells.empty()) {
            return;
        }

        struct Dot {
            Vector3 position;
            float strength;
        };
        std::vector<Dot> dots;
        for (std::size_t i = 1; i < cells.size(); ++i) {
            const float distance = Vector2Distance(cells[i - 1], cells[i]);
            if (distance > zioop::CellSize * 1.5f) {
                continue;
            }
            const int count = std::max(1, static_cast<int>(std::round(distance / DotSpacing)));
            const float strength = 0.5f + 0.5f * static_cast<float>(i) / static_cast<float>(cells.size() - 1);
            for (int step = 0; step < count; ++step) {
                const auto at = Vector2Lerp(cells[i - 1], cells[i], static_cast<float>(step) / static_cast<float>(count));
                dots.push_back({onGround(view, at.x, at.y), strength});
            }
        }

        const OverlayScope overlay;
        drawCell(view, cells.back(), color);
        for (const auto &[position, strength]: dots) {
            DrawSphereEx(position, 0.075f, 6, 8, Fade(Color{24, 18, 34, 255}, strength * 0.9f));
        }
        for (const auto &[position, strength]: dots) {
            DrawSphereEx(position, 0.052f, 6, 8, Fade(ui::Gold, strength));
        }
    }
}
