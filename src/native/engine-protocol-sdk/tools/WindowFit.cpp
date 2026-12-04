// WindowFit.cpp

#include "tools/WindowFit.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace
{
    using Rectangle = EngineWindow::Rectangle;

    constexpr float CaptionMargin = 10.0f;  // free space left and right of a caption
    constexpr float KeptMargin = 16.0f;     // the most of a parent's margin around its children kept
    constexpr float WidthStep = 16.0f;      // a wrapping caption's growth while its lines do not fit
    constexpr float Unchanged = 0.5f;       // less growth than this changes nothing
    constexpr int MaximumDepth = 32;

    float Right(const Rectangle& rectangle)
    {
        return rectangle.x + rectangle.width;
    }

    float Centre(const Rectangle& rectangle)
    {
        return rectangle.x + rectangle.width * 0.5f;
    }

    void Collect(EngineWindow* window, std::vector<EngineWindow*>& windows, int depth)
    {
        windows.push_back(window);
        if (depth < MaximumDepth)
        {
            for (EngineWindow* child = window->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
            {
                Collect(child, windows, depth + 1);
            }
        }
    }

    // How much wider the window must be for its caption (0: it fits).
    float GetCaptionGrowth(EngineWindow* window)
    {
        if (window->IsKindOf(EngineClasses::EditWindow) || window->IsKindOf(EngineClasses::ListBoxWindow) ||
            window->IsKindOf(EngineClasses::ComboBoxWindow))
        {
            return 0.0f;  // typed text and items: the window scrolls them
        }
        const std::string text(window->GetText());
        if (text.empty())
        {
            return 0.0f;
        }
        const Rectangle rectangle = window->GetRectangle();
        const EngineWindow::Size line = window->MeasureText(text);
        if (!window->IsWrapping())
        {
            return std::max(0.0f, line.width + 2.0f * CaptionMargin - rectangle.width);
        }
        const auto linesFit = [&](float width)
        { return window->MeasureText(text, width - 2.0f * CaptionMargin).height <= rectangle.height; };
        if (line.height <= 0.0f || linesFit(rectangle.width))
        {
            return 0.0f;
        }
        // as many lines as its height holds, each as long as the text spread over them, then wider
        // until the words broken there fit
        const float lines = std::max(1.0f, std::floor(rectangle.height / line.height));
        float width = std::max(rectangle.width, line.width / lines + 2.0f * CaptionMargin);
        const float screenWidth = EngineUserInterface::GetScreenSize().width;
        while (width < screenWidth && !linesFit(width))
        {
            width += WidthStep;
        }
        return std::min(width, screenWidth) - rectangle.width;
    }

    // child, a child of parent, grows by growth, centred; its siblings follow (see WindowFit.h).
    void Grow(EngineWindow* parent, EngineWindow* child, float growth)
    {
        const Rectangle grown = child->GetRectangle();
        const float half = growth * 0.5f;
        for (EngineWindow* sibling = parent->GetFirstChild(); sibling != nullptr; sibling = sibling->GetNextSibling())
        {
            if (sibling == child)
            {
                continue;
            }
            Rectangle rectangle = sibling->GetRectangle();
            if (rectangle.x <= grown.x && Right(rectangle) >= Right(grown))
            {
                rectangle.x -= half;
                rectangle.width += growth;
            }
            else if (rectangle.y < grown.y + grown.height && grown.y < rectangle.y + rectangle.height)
            {
                rectangle.x += Centre(rectangle) < Centre(grown) ? -half : half;
            }
            else
            {
                continue;
            }
            sibling->SetRectangle(rectangle);
        }
        child->SetRectangle({grown.x - half, grown.y, grown.width + growth, grown.height});
    }

    // Fits parent's children to their texts; how much wider parent must be for them.
    float FitChildren(EngineWindow* parent, int depth)
    {
        if (depth >= MaximumDepth || parent->GetFirstChild() == nullptr)
        {
            return 0.0f;
        }
        const auto extent = [parent](float& left, float& right)
        {
            left = right = Centre(parent->GetFirstChild()->GetRectangle());
            for (EngineWindow* child = parent->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
            {
                const Rectangle rectangle = child->GetRectangle();
                left = std::min(left, rectangle.x);
                right = std::max(right, Right(rectangle));
            }
        };
        float layoutLeft = 0.0f;
        float layoutRight = 0.0f;
        extent(layoutLeft, layoutRight);
        for (EngineWindow* child = parent->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
        {
            const float growth = std::max(FitChildren(child, depth + 1), GetCaptionGrowth(child));
            if (growth >= Unchanged)
            {
                Grow(parent, child, growth);
            }
        }
        const float width = parent->GetRectangle().width;
        const float margin = std::clamp(std::min(layoutLeft, width - layoutRight), 0.0f, KeptMargin);
        float left = 0.0f;
        float right = 0.0f;
        extent(left, right);
        const float overLeft = std::max(0.0f, margin - left);
        const float overRight = std::max(0.0f, right - (width - margin));
        if (overLeft >= Unchanged)
        {
            for (EngineWindow* child = parent->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
            {
                Rectangle rectangle = child->GetRectangle();
                rectangle.x += overLeft;
                child->SetRectangle(rectangle);
            }
        }
        return overLeft + overRight;
    }
}

void WindowFit::Apply(EngineWindow* window)
{
    if (window == nullptr)
    {
        return;
    }
    std::vector<EngineWindow*> windows;
    Collect(window, windows, 0);
    const bool same = windows.size() == originals.size() &&
                      std::equal(windows.begin(), windows.end(), originals.begin(),
                                 [](const EngineWindow* made, const Original& original) { return made == original.window; });
    if (same)
    {
        for (const Original& original : originals)
        {
            original.window->SetRectangle(original.rectangle);
        }
    }
    else
    {
        // another window (or one made again): its rectangles are its layout's
        originals.clear();
        for (EngineWindow* made : windows)
        {
            originals.push_back({made, made->GetRectangle()});
        }
    }
    const float growth = std::max(FitChildren(window, 0), GetCaptionGrowth(window));
    if (growth >= Unchanged)
    {
        const Rectangle rectangle = window->GetRectangle();
        window->SetRectangle({rectangle.x - growth * 0.5f, rectangle.y, rectangle.width + growth, rectangle.height});
    }
}
