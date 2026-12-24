// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "panel_impl.hpp"

namespace view_ferry {
    namespace {
        using Wide = std::int64_t;
        constexpr int INF = (std::numeric_limits<int>::max)();

        int extent(Wide value) noexcept {
            return static_cast<int>(
                std::max<Wide>(0, std::min<Wide>(INF, value)));
        }

        int dim(LayoutValue rule, int available, int natural, int minimum,
                int maximum, bool fill_auto) noexcept {
            int wanted = natural;
            switch (rule.kind) {
                case LayoutValueKind::PIXELS:
                    wanted = static_cast<int>(
                        std::round(static_cast<double>(rule.value)));
                    break;
                case LayoutValueKind::PERCENT:
                    if (available >= 0) {
                        wanted = static_cast<int>(
                            std::round(static_cast<double>(available) *
                                       rule.value / 100.0));
                    }
                    break;
                case LayoutValueKind::AUTO:
                    if (available >= 0 && fill_auto) {
                        wanted = available;
                    }
                    break;
                case LayoutValueKind::STRETCH:
                    if (available >= 0) {
                        wanted = available;
                    }
                    break;
                case LayoutValueKind::CONTENT:
                    break;
            }
            return std::max(minimum, std::min(maximum, wanted));
        }

        double weight(LayoutValue rule) noexcept {
            return rule.value == 0.0f ? 1.0 : rule.value;
        }

        int aligned(LayoutAlignment alignment, int spare) noexcept {
            switch (alignment) {
                case LayoutAlignment::CENTER:
                    return spare / 2;
                case LayoutAlignment::END:
                    return spare;
                default:
                    return 0;
            }
        }

        int offset_pixels(LayoutValue rule, int available = -1) noexcept {
            if (rule.kind == LayoutValueKind::PERCENT && available >= 0) {
                return static_cast<int>(std::round(
                    static_cast<double>(available) * rule.value / 100.0));
            }
            if (rule.kind != LayoutValueKind::PIXELS) {
                return 0;
            }
            return static_cast<int>(
                std::round(static_cast<double>(rule.value)));
        }

        // Extra space from a capped stretch item is distributed again to the
        // remaining items. Cumulative rounding accounts for each spare unit.
        struct Track {
            int length = 0;
            int maximum = 0;
            double weight = 0.0;
        };

        void distribute(std::vector<Track>& tracks, int spare) noexcept {
            while (spare > 0) {
                double total = 0.0;
                for (const auto& track : tracks) {
                    if (track.length < track.maximum) {
                        total += track.weight;
                    }
                }
                if (total == 0.0) {
                    return;
                }
                double sum = 0.0;
                int distributed = 0;
                int previous = 0;
                for (auto& track : tracks) {
                    if (track.length == track.maximum || track.weight == 0.0) {
                        continue;
                    }
                    sum += track.weight;
                    const int share =
                        static_cast<int>(std::round(spare * (sum / total)));
                    const int increase = std::min(track.maximum - track.length,
                                                  share - previous);
                    track.length += increase;
                    distributed += increase;
                    previous = share;
                }
                if (distributed == 0) {
                    return;
                }
                spare -= distributed;
            }
        }

        ErrorCode place(Control& control, const LayoutRect& rect,
                        ControlSize viewport) noexcept {
            // Win32 children require positive extents. Put an empty box just
            // outside the parent's clip without changing the visibility flag.
            const ControlPosition position{
                rect.width ? rect.x : viewport.width,
                rect.height ? rect.y : viewport.height};
            const ControlSize size{std::max(1, rect.width),
                                   std::max(1, rect.height)};
            ControlPosition previous_position;
            auto status = control.position(previous_position);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            if (previous_position.x != position.x ||
                previous_position.y != position.y) {
                status = control.set_position(position);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
            ControlSize previous_size;
            status = control.size(previous_size);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            return previous_size.width == size.width &&
                           previous_size.height == size.height
                       ? ErrorCode::SUCCESS
                       : control.set_size(size);
        }
    }  // namespace

    struct Panel::Impl::LayoutPass {
        const PanelFlowLayout& flow;
        ControlSize viewport;
        int gap;
        bool arranging;
        int width;
        int height;
        std::vector<Placement> items;

        LayoutPass(const PanelFlowLayout& flow, ControlSize viewport, int gap,
                   bool arranging) noexcept
            : flow(flow),
              viewport(viewport),
              gap(gap),
              arranging(arranging),
              width(extent(static_cast<Wide>(viewport.width) -
                           flow.padding.left - flow.padding.right)),
              height(extent(static_cast<Wide>(viewport.height) -
                            flow.padding.top - flow.padding.bottom)) {}

        ErrorCode run(ControlSize& needed) noexcept;
        ErrorCode constraints(ControlSize& content) noexcept;
        ErrorCode row(ControlSize& content);
        ErrorCode grid(std::size_t columns, ControlSize& content);

        ErrorCode read(Placement& item, int available) noexcept {
            if (item.measure_width == available) {
                return ErrorCode::SUCCESS;
            }
            const auto status = item.child->control->measure(
                std::max(1, available), item.measured);
            if (status == ErrorCode::SUCCESS) {
                item.measure_width = available;
            }
            return status;
        }
    };

    ErrorCode Panel::Impl::LayoutPass::constraints(
        ControlSize& content) noexcept {
        for (auto& item : items) {
            const auto& c = item.child->constraints;
            const Wide x_insets =
                static_cast<Wide>(c.margin.left) + c.margin.right +
                offset_pixels(c.left, width) + offset_pixels(c.right, width);
            const int available =
                std::min(c.max_width, extent(width - x_insets));
            if (arranging) {
                const LayoutRect parent{flow.padding.left, flow.padding.top,
                                        width, height};
                LayoutSize desired;
                if (c.width.kind == LayoutValueKind::CONTENT) {
                    const auto status = read(item, available);
                    if (status != ErrorCode::SUCCESS) {
                        return status;
                    }
                    desired.width = std::min(available, item.measured.width);
                }
                auto status = layout_resolve(parent, c, desired, item.rect);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
                if (c.height.kind == LayoutValueKind::CONTENT) {
                    status = read(item, item.rect.width);
                    if (status != ErrorCode::SUCCESS) {
                        return status;
                    }
                    desired.height = item.measured.height;
                    status = layout_resolve(parent, c, desired, item.rect);
                    if (status != ErrorCode::SUCCESS) {
                        return status;
                    }
                }
                continue;
            }
            const Wide y_insets = static_cast<Wide>(c.margin.top) +
                                  c.margin.bottom + offset_pixels(c.top) +
                                  offset_pixels(c.bottom);
            auto status = read(item, available);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            const bool fill = c.width.kind == LayoutValueKind::AUTO ||
                              c.width.kind == LayoutValueKind::STRETCH;
            const int item_width = dim(c.width, fill ? -1 : width,
                                       std::min(available, item.measured.width),
                                       c.min_width, c.max_width, false);
            status = read(item,
                          fill ? std::max(c.min_width, available) : item_width);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            const int item_height = dim(c.height, -1, item.measured.height,
                                        c.min_height, c.max_height, false);
            content.width =
                std::max(content.width, extent(item_width + x_insets));
            content.height =
                std::max(content.height, extent(item_height + y_insets));
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::LayoutPass::row(ControlSize& content) {
        std::vector<Track> tracks(items.size());
        Wide insets = static_cast<Wide>(gap) * (items.size() - 1);
        for (const auto& item : items) {
            insets += static_cast<Wide>(item.child->constraints.margin.left) +
                      item.child->constraints.margin.right;
        }
        const int available = extent(width - insets);
        Wide reserved = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            auto& item = items[i];
            const auto& c = item.child->constraints;
            auto& track = tracks[i];
            if (c.width.kind == LayoutValueKind::STRETCH) {
                track.length = c.min_width;
                track.maximum = c.max_width;
                track.weight = weight(c.width);
            } else {
                const auto status = read(item, available);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
                track.length = dim(c.width, available, item.measured.width,
                                   c.min_width, c.max_width, false);
                track.maximum = track.length;
            }
            reserved += track.length;
        }
        if (reserved > available) {
            Wide prefix = 0;
            int previous = 0;
            for (auto& track : tracks) {
                prefix += track.length;
                const int next = static_cast<int>(std::round(
                    static_cast<double>(available) * prefix / reserved));
                track.length = next - previous;
                previous = next;
            }
        } else {
            distribute(tracks, available - static_cast<int>(reserved));
        }
        Wide x = flow.padding.left;
        int row_height = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            auto& item = items[i];
            const auto& c = item.child->constraints;
            const int allocated = tracks[i].length;
            const auto status = read(item, allocated);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            x += c.margin.left;
            item.rect.x = extent(x);
            item.rect.width = allocated;
            const Wide margins =
                static_cast<Wide>(c.margin.top) + c.margin.bottom;
            const int available_y = arranging ? extent(height - margins) : -1;
            const int natural = dim(c.height, available_y, item.measured.height,
                                    c.min_height, c.max_height, false);
            item.rect.height = natural;
            row_height = std::max(row_height, extent(natural + margins));
            x += static_cast<Wide>(allocated) + c.margin.right + gap;
        }
        if (arranging) {
            row_height = height;
        }
        for (auto& item : items) {
            const auto& c = item.child->constraints;
            const int inner = extent(static_cast<Wide>(row_height) -
                                     c.margin.top - c.margin.bottom);
            const int h = dim(c.height, inner, item.rect.height, c.min_height,
                              c.max_height,
                              c.vertical_alignment == LayoutAlignment::STRETCH);
            item.rect.height = std::min(h, inner);
            item.rect.y =
                extent(static_cast<Wide>(flow.padding.top) + c.margin.top +
                       aligned(c.vertical_alignment, inner - item.rect.height));
        }
        content = {extent(x - gap - flow.padding.left), row_height};
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::LayoutPass::grid(std::size_t columns,
                                            ControlSize& content) {
        const std::size_t rows = 1 + (items.size() - 1) / columns;
        std::vector<Track> tracks(rows);
        const Wide gaps = static_cast<Wide>(gap) * (columns - 1);
        const int distributable = extent(width - gaps);
        const auto edge = [distributable, columns](std::size_t col) noexcept {
            return static_cast<int>(static_cast<Wide>(distributable) * col /
                                    columns);
        };
        int preferred_column = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto col = i % columns;
            const int col_width = edge(col + 1) - edge(col);
            auto& item = items[i];
            const auto& c = item.child->constraints;
            const Wide horizontal =
                static_cast<Wide>(c.margin.left) + c.margin.right;
            const int available = extent(col_width - horizontal);
            auto status = read(item, available);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            const auto natural_width =
                dim(c.width, available, item.measured.width, c.min_width,
                    c.max_width, false);
            preferred_column =
                std::max(preferred_column, extent(natural_width + horizontal));
            const int desired_width =
                dim(c.width, available, item.measured.width, c.min_width,
                    c.max_width,
                    c.horizontal_alignment == LayoutAlignment::STRETCH);
            item.rect.width = std::min(available, desired_width);
            item.rect.x = extent(
                static_cast<Wide>(flow.padding.left) + edge(col) +
                static_cast<Wide>(gap) * col + c.margin.left +
                aligned(c.horizontal_alignment, available - item.rect.width));
            status = read(item, item.rect.width);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            const Wide vertical =
                static_cast<Wide>(c.margin.top) + c.margin.bottom;
            auto& track = tracks[i / columns];
            const auto height_kind = c.height.kind;
            if (columns == 1 && arranging &&
                height_kind == LayoutValueKind::STRETCH) {
                const int preferred = dim(c.height, -1, item.measured.height,
                                          c.min_height, c.max_height, false);
                track.length = extent(preferred + vertical);
                track.maximum = extent(c.max_height + vertical);
                track.weight = weight(c.height);
            } else {
                const int available_y =
                    arranging && height_kind == LayoutValueKind::PERCENT
                        ? extent(height - vertical)
                        : -1;
                const int desired_height =
                    dim(c.height, available_y, item.measured.height,
                        c.min_height, c.max_height, false);
                track.length =
                    std::max(track.length, extent(desired_height + vertical));
                track.maximum = track.length;
                item.rect.height = desired_height;
            }
        }
        const auto gaps_y = static_cast<Wide>(gap) * (rows - 1);
        Wide used = gaps_y;
        for (const auto& track : tracks) {
            used += track.length;
        }
        if (arranging) {
            distribute(tracks, extent(height - used));
        }
        Wide y = flow.padding.top;
        for (std::size_t row_index = 0; row_index < rows; ++row_index) {
            const auto row_height = tracks[row_index].length;
            const auto first = row_index * columns;
            const auto count = std::min(columns, items.size() - first);
            for (std::size_t col = 0; col < count; ++col) {
                auto& item = items[first + col];
                const auto& c = item.child->constraints;
                const int inner = extent(static_cast<Wide>(row_height) -
                                         c.margin.top - c.margin.bottom);
                const int h =
                    dim(c.height, inner, item.rect.height, c.min_height,
                        c.max_height,
                        c.vertical_alignment == LayoutAlignment::STRETCH);
                item.rect.height =
                    std::min(inner, c.height.kind == LayoutValueKind::PERCENT
                                        ? item.rect.height
                                        : h);
                item.rect.y = extent(
                    y + c.margin.top +
                    aligned(c.vertical_alignment, inner - item.rect.height));
            }
            y += static_cast<Wide>(row_height) + gap;
        }
        content = {extent(static_cast<Wide>(preferred_column) * columns + gaps),
                   extent(y - flow.padding.top - gap)};
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::LayoutPass::run(ControlSize& needed) noexcept {
        const auto mode = flow.collapse_below > 0 &&
                                  viewport.width < flow.collapse_below &&
                                  (flow.mode == PanelLayoutMode::ROW ||
                                   flow.mode == PanelLayoutMode::GRID)
                              ? PanelLayoutMode::COLUMN
                              : flow.mode;
        ControlSize content{};
        try {
            ErrorCode status = ErrorCode::SUCCESS;
            if (!items.empty()) {
                switch (mode) {
                    case PanelLayoutMode::CONSTRAINTS:
                        status = constraints(content);
                        break;
                    case PanelLayoutMode::ROW:
                        status = row(content);
                        break;
                    case PanelLayoutMode::COLUMN:
                        status = grid(1, content);
                        break;
                    case PanelLayoutMode::GRID:
                        status = grid(
                            std::min<std::size_t>(flow.columns, items.size()),
                            content);
                        break;
                }
            }
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (arranging) {
            for (const auto& item : items) {
                const auto status =
                    place(*item.child->control, item.rect, viewport);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
        }
        needed = {std::max(1, std::min(viewport.width,
                                       extent(static_cast<Wide>(content.width) +
                                              flow.padding.left +
                                              flow.padding.right))),
                  std::max(1, extent(static_cast<Wide>(content.height) +
                                     flow.padding.top + flow.padding.bottom))};
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::layout(ControlSize viewport, bool arranging,
                                  ControlSize& needed) noexcept {
        LayoutPass pass(flow, viewport,
                        flow.gap < 0 ? host.theme.spacing : flow.gap,
                        arranging);
        try {
            pass.items.reserve(children.size());
            for (const auto& child : children) {
                if (!child.has_layout) {
                    continue;
                }
                if (arranging) {
                    Control* parent = nullptr;
                    const auto status = child.control->parent(parent);
                    if (status != ErrorCode::SUCCESS) {
                        return status;
                    }
                    if (parent != &owner) {
                        continue;
                    }
                }
                Placement item{};
                item.child = &child;
                pass.items.push_back(item);
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return pass.run(needed);
    }
}  // namespace view_ferry
