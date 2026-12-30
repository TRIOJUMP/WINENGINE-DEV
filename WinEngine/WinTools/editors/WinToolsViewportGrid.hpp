#pragma once

#include <SFML/Graphics.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace win::tools {

inline void drawAdaptiveViewportGrid(
    sf::RenderWindow& window,
    const sf::View& view,
    const sf::FloatRect& canvasPixels,
    float baseStep = 16.f,
    bool showAxes = true) {
    const sf::Vector2f viewSize = view.getSize();
    const sf::Vector2f viewCenter = view.getCenter();
    const float left = viewCenter.x - viewSize.x * 0.5f;
    const float top = viewCenter.y - viewSize.y * 0.5f;
    const float right = left + viewSize.x;
    const float bottom = top + viewSize.y;

    sf::RectangleShape bg(viewSize);
    bg.setPosition({left, top});
    bg.setFillColor(sf::Color(21, 27, 36));
    window.draw(bg);

    const float pxPerWorldX = canvasPixels.size.x / std::max(0.001f, viewSize.x);
    const float pxPerWorldY = canvasPixels.size.y / std::max(0.001f, viewSize.y);
    const float minPxPerWorld = std::min(pxPerWorldX, pxPerWorldY);

    float gridStep = std::max(1.f, baseStep);
    while (gridStep * minPxPerWorld < 12.f) {
        gridStep *= 2.f;
    }

    // Une ligne de moins d'un pixel peut tomber entre deux centres de pixels et ne rien allumer
    // (grille invisible) : chaque ligne fait exactement un pixel, calé sur la grille de l'écran.
    const float ppx = std::max(0.01f, pxPerWorldX);
    const float ppy = std::max(0.01f, pxPerWorldY);
    const float lineThicknessX = 1.f / ppx;
    const float lineThicknessY = 1.f / ppy;
    const auto snapX = [&](float x) {
        const float pixel = std::floor(canvasPixels.position.x + (x - left) * ppx + 0.001f);
        return left + (pixel - canvasPixels.position.x) / ppx;
    };
    const auto snapY = [&](float y) {
        const float pixel = std::floor(canvasPixels.position.y + (y - top) * ppy + 0.001f);
        return top + (pixel - canvasPixels.position.y) / ppy;
    };

    // Guard against huge line counts at extreme zooms
    const float startX = std::floor(left / gridStep) * gridStep;
    const float startY = std::floor(top / gridStep) * gridStep;
    const int countX = static_cast<int>(std::ceil((right - startX) / gridStep)) + 1;
    const int countY = static_cast<int>(std::ceil((bottom - startY) / gridStep)) + 1;

    if (countX <= 400 && countY <= 400) {
        sf::VertexArray lines(sf::PrimitiveType::Triangles);
        const auto appendRect = [&](float rx, float ry, float rw, float rh, sf::Color c) {
            lines.append({{rx, ry}, c});
            lines.append({{rx + rw, ry}, c});
            lines.append({{rx + rw, ry + rh}, c});
            lines.append({{rx, ry}, c});
            lines.append({{rx + rw, ry + rh}, c});
            lines.append({{rx, ry + rh}, c});
        };
        for (float x = startX; x <= right; x += gridStep) {
            const int idx = static_cast<int>(std::lround(x / gridStep));
            const sf::Color c = (idx % 5 == 0)
                ? sf::Color(54, 66, 82, 220)
                : sf::Color(37, 47, 61, 185);
            appendRect(snapX(x), top, lineThicknessX, viewSize.y, c);
        }
        for (float y = startY; y <= bottom; y += gridStep) {
            const int idx = static_cast<int>(std::lround(y / gridStep));
            const sf::Color c = (idx % 5 == 0)
                ? sf::Color(54, 66, 82, 220)
                : sf::Color(37, 47, 61, 185);
            appendRect(left, snapY(y), viewSize.x, lineThicknessY, c);
        }
        window.draw(lines);
    }

    if (showAxes) {
        const float axisThicknessX = 1.6f / std::max(0.01f, pxPerWorldX);
        const float axisThicknessY = 1.6f / std::max(0.01f, pxPerWorldY);
        if (top <= 0.f && bottom >= 0.f) {
            sf::RectangleShape xAxis({viewSize.x, axisThicknessY});
            xAxis.setPosition({left, -axisThicknessY * 0.5f});
            xAxis.setFillColor(sf::Color(220, 96, 96, 235));
            window.draw(xAxis);
        }
        if (left <= 0.f && right >= 0.f) {
            sf::RectangleShape yAxis({axisThicknessX, viewSize.y});
            yAxis.setPosition({-axisThicknessX * 0.5f, top});
            yAxis.setFillColor(sf::Color(92, 184, 220, 235));
            window.draw(yAxis);
        }
    }
}

inline void drawViewportOriginLabels(
    const sf::RenderWindow& window,
    const sf::View& view,
    const sf::FloatRect& canvasPixels,
    bool showAxes = true) {
    if (!showAxes) return;
    const sf::Vector2u ws = window.getSize();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, ds.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, ds.y));

    const sf::Vector2f viewSize = view.getSize();
    const sf::Vector2f viewCenter = view.getCenter();
    const float left = viewCenter.x - viewSize.x * 0.5f;
    const float top = viewCenter.y - viewSize.y * 0.5f;
    const float right = left + viewSize.x;
    const float bottom = top + viewSize.y;

    auto worldToImGui = [&](sf::Vector2f world) -> ImVec2 {
        const float u = (world.x - left) / std::max(0.001f, viewSize.x);
        const float v = (world.y - top) / std::max(0.001f, viewSize.y);
        return ImVec2(
            (canvasPixels.position.x + u * canvasPixels.size.x) / sx,
            (canvasPixels.position.y + v * canvasPixels.size.y) / sy);
    };

    const ImVec2 clipMin(canvasPixels.position.x / sx, canvasPixels.position.y / sy);
    const ImVec2 clipMax(
        (canvasPixels.position.x + canvasPixels.size.x) / sx,
        (canvasPixels.position.y + canvasPixels.size.y) / sy);

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->PushClipRect(clipMin, clipMax, true);

    if (left <= 0.f && right >= 0.f && top <= 0.f && bottom >= 0.f) {
        const ImVec2 o = worldToImGui({0.f, 0.f});
        dl->AddCircleFilled(o, 3.f, IM_COL32(255, 240, 140, 235));
        dl->AddText(ImVec2(o.x + 6.f, o.y + 4.f), IM_COL32(255, 242, 150, 245), "0,0");
    }
    if (top <= 0.f && bottom >= 0.f) {
        const ImVec2 xp = worldToImGui({right, 0.f});
        dl->AddText(ImVec2(clipMax.x - 16.f, std::clamp(xp.y + 4.f, clipMin.y + 4.f, clipMax.y - 18.f)),
                    IM_COL32(220, 96, 96, 255), "X");
    }
    if (left <= 0.f && right >= 0.f) {
        const ImVec2 yp = worldToImGui({0.f, top});
        dl->AddText(ImVec2(std::clamp(yp.x + 6.f, clipMin.x + 4.f, clipMax.x - 18.f), clipMin.y + 4.f),
                    IM_COL32(92, 184, 220, 255), "Y");
    }

    dl->PopClipRect();
}

// Snap-to-grid partagé entre tous les ateliers WinTools (Animation, Particules, Tiled, Entité, Fighting).
inline float snapFloatToGrid(float value, bool enabled, float step) noexcept {
    if (!enabled || step <= 0.001f || !std::isfinite(value)) return value;
    return std::round(value / step) * step;
}

inline sf::Vector2f snapVectorToGrid(sf::Vector2f v, bool enabled, float step) noexcept {
    return {
        snapFloatToGrid(v.x, enabled, step),
        snapFloatToGrid(v.y, enabled, step)
    };
}

inline bool drawSnapGridControls(bool& snapEnabled, float& gridStep, const char* idSuffix = "") {
    bool changed = false;
    ImGui::PushID(idSuffix);
    changed |= ImGui::Checkbox("Snap grille", &snapEnabled);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(76.f);
    int stepIdx = 3;
    constexpr float kSteps[] = {1.f, 2.f, 4.f, 8.f, 16.f, 32.f, 64.f};
    constexpr const char* kStepLabels[] = {"1 px", "2 px", "4 px", "8 px", "16 px", "32 px", "64 px"};
    for (int i = 0; i < 7; ++i) {
        if (std::abs(gridStep - kSteps[i]) < 0.5f) {
            stepIdx = i;
            break;
        }
    }
    if (ImGui::Combo("##pas", &stepIdx, kStepLabels, 7)) {
        gridStep = kSteps[stepIdx];
        changed = true;
    }
    ImGui::PopID();
    return changed;
}

// Texte d'aide de navigation unifié.
inline const char* viewportNavigationHint() noexcept {
    return "Vue : clic droit / molette / Espace+glisser | Zoom : molette | Home : recentrer";
}

} // namespace win::tools

