#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <utility>
#include <vector>

#include "window/WindowAnimationFacts.hpp"

namespace hyprimate::animation {
    // Keeps dispatcher intent tied to one live window and its original layout
    // context. The weak reference prevents a destroyed window from being kept
    // alive just because a dispatcher recently targeted it.
    template <class WeakWindow, class Window>
    class MovementTargetLease {
    public:
        void mark(WindowId id, MonitorId monitor, WorkspaceId workspace, WeakWindow window,
            Clock::time_point expires) {
            std::erase_if(m_targets, [&](const Target &target) {
                return target.id == id || target.window.expired();
            });
            m_targets.push_back({.id = id, .monitor = monitor, .workspace = workspace,
                .window = std::move(window), .expires = expires});
        }

        [[nodiscard]] bool matches(WindowId id, MonitorId monitor, WorkspaceId workspace,
            const Window &window, Clock::time_point now) {
            std::erase_if(m_targets, [&](const Target &target) {
                if (target.expires <= now || target.window.expired()) return true;
                if (target.id != id) return false;
                const auto live = target.window.lock();
                return !live || live != window || target.monitor != monitor || target.workspace != workspace;
            });
            return std::any_of(m_targets.begin(), m_targets.end(), [&](const Target &target) {
                return target.id == id && target.monitor == monitor && target.workspace == workspace &&
                    target.window.lock() == window;
            });
        }

        void consume(WindowId id) {
            std::erase_if(m_targets, [&](const Target &target) { return target.id == id; });
        }

        void forget(WindowId id) {
            std::erase_if(m_targets, [&](const Target &target) {
                return target.id == id || target.window.expired();
            });
        }

        [[nodiscard]] std::size_t size() const noexcept { return m_targets.size(); }

    private:
        struct Target {
            WindowId id = 0;
            MonitorId monitor = 0;
            WorkspaceId workspace = 0;
            WeakWindow window;
            Clock::time_point expires;
        };
        std::vector<Target> m_targets;
    };
}
