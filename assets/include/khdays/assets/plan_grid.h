// Which of many plan triangles lie near a place, without trying each: their boxes on a grid of the floor plan. Made
// anew when the count of them changes (they are read line by line, then only looked up, by one thread).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace khdays::assets::days {

class PlanGrid {
public:
    using Box = std::array<double, 4>;  // x z of its least corner, x z of its greatest

    // The triangles whose boxes meet a box, in their order; `box(i)` gives the i-th of `count`
    template <typename BoxOf>
    const std::vector<std::size_t>& near(const Box& at, std::size_t count, const BoxOf& box) const {
        if (count != count_)
            build(count, box);
        found_.clear();
        if (count == 0)
            return found_;
        const auto span = cells(at);
        for (std::size_t z = span[1]; z <= span[3]; ++z)
            for (std::size_t x = span[0]; x <= span[2]; ++x)
                for (const std::size_t i : cell_[z * kAcross + x])
                    if (meet(boxes_[i], at))
                        found_.push_back(i);
        std::sort(found_.begin(), found_.end());
        found_.erase(std::unique(found_.begin(), found_.end()), found_.end());
        return found_;
    }

private:
    static constexpr std::size_t kAcross = 64;
    static constexpr double kOn = 0.02;  // (a place this near a triangle's box may be on its side)

    static bool meet(const Box& a, const Box& b) {
        return a[0] <= b[2] + kOn && a[2] >= b[0] - kOn && a[1] <= b[3] + kOn && a[3] >= b[1] - kOn;
    }
    std::array<std::size_t, 4> cells(const Box& b) const {
        std::array<std::size_t, 4> out{};
        for (std::size_t k = 0; k < 4; ++k) {
            const double size = std::max(all_[2 + k % 2] - all_[k % 2], 1e-6) / static_cast<double>(kAcross);
            const double at = (b[k] + (k < 2 ? -kOn : kOn) - all_[k % 2]) / size;
            out[k] = static_cast<std::size_t>(std::clamp(at, 0.0, static_cast<double>(kAcross - 1)));
        }
        return out;
    }
    template <typename BoxOf> void build(std::size_t count, const BoxOf& box) const {
        count_ = count;
        boxes_.clear();
        all_ = {INFINITY, INFINITY, -INFINITY, -INFINITY};
        for (std::size_t i = 0; i < count; ++i) {
            boxes_.push_back(box(i));
            for (std::size_t k = 0; k < 2; ++k) {
                all_[k] = std::min(all_[k], boxes_[i][k]);
                all_[k + 2] = std::max(all_[k + 2], boxes_[i][k + 2]);
            }
        }
        cell_.assign(kAcross * kAcross, {});
        for (std::size_t i = 0; i < count; ++i) {
            const auto span = cells(boxes_[i]);
            for (std::size_t z = span[1]; z <= span[3]; ++z)
                for (std::size_t x = span[0]; x <= span[2]; ++x)
                    cell_[z * kAcross + x].push_back(i);
        }
    }

    mutable std::size_t count_ = 0;
    mutable Box all_{};
    mutable std::vector<Box> boxes_;
    mutable std::vector<std::vector<std::size_t>> cell_;
    mutable std::vector<std::size_t> found_;
};

}  // namespace khdays::assets::days
