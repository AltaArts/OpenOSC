#include "openosc/ui/scope/painter.hpp"

namespace openosc::plot {
void Painter::grid() {
    const auto &options = model_.options();
    const auto mode = options.grid;
    if (mode == Grid::None || !options.gridBrightness) // At 0 % the grid is the background: nothing to draw.
        return;
    const int w = lv_area_get_width(&area_) - 1, h = lv_area_get_height(&area_) - 1;
    if (w < 1 || h < 1) return;
    constexpr unsigned columns = PlotFrame::HorizontalDivisions, ticks = 5;
    const unsigned rows = PlotFrame::verticalDivisions(options.usesSquareGrid());
    // Its brightness (GitHub #86) is one opaque colour over the background, as the grid at 100 %.
    Path path(layer_, area_, ColorShade::toward(palette_.grid, palette_.background, options.gridBrightness), 255, 1,
              model_.statistics());
    if (mode != Grid::Axes) {
        for (unsigned i = 0; i <= columns; ++i) {
            const int x = i * w / columns;
            path.vertex(x, 0);
            path.vertex(x, h);
            path.gap();
        }
        for (unsigned i = 0; i <= rows; ++i) {
            const int y = i * h / rows;
            path.vertex(0, y);
            path.vertex(w, y);
            path.gap();
        }
    } else {
        path.vertex(0, h / 2);
        path.vertex(w, h / 2);
        path.gap();
        path.vertex(w / 2, 0);
        path.vertex(w / 2, h);
        path.gap();
    }
    if (mode == Grid::Full) {
        for (unsigned i = 1; i < columns * ticks; ++i)
            if (i % ticks) {
                const int x = i * w / (columns * ticks);
                path.vertex(x, h / 2 - 2);
                path.vertex(x, h / 2 + 2);
                path.gap();
            }
        for (unsigned i = 1; i < rows * ticks; ++i)
            if (i % ticks) {
                const int y = i * h / (rows * ticks);
                path.vertex(w / 2 - 2, y);
                path.vertex(w / 2 + 2, y);
                path.gap();
            }
    }
}
} // namespace openosc::plot
