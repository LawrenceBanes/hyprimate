#include <limits>
#include <memory>

#include "Check.hpp"
#include "window/MovementTargetLease.hpp"
#include "window/WindowTracker.hpp"

using namespace hyprimate;
using namespace hyprimate::animation;

int main() {
    CHECK(movement_scope_allows(MovementScope::All, MovementIntent::None));
    CHECK(movement_scope_allows(MovementScope::Targeted, MovementIntent::Targeted));
    CHECK(movement_scope_allows(MovementScope::Targeted, MovementIntent::Dragged));
    CHECK(!movement_scope_allows(MovementScope::Targeted, MovementIntent::None));
    CHECK(movement_scope_allows(MovementScope::Dragged, MovementIntent::Dragged));
    CHECK(!movement_scope_allows(MovementScope::Dragged, MovementIntent::Targeted));
    CHECK(!movement_scope_allows(MovementScope::Targeted, MovementIntent::None));
    CHECK(movement_scope_allows(MovementScope::All, MovementIntent::None));
    const auto issued = Clock::time_point{} + std::chrono::seconds(1);
    const auto expires = issued + std::chrono::milliseconds(750);

    using TargetLease = MovementTargetLease<std::weak_ptr<int>, std::shared_ptr<int>>;
    TargetLease lease;
    auto live_window = std::make_shared<int>(1);
    lease.mark(8, 2, 3, live_window, expires);
    CHECK(lease.matches(8, 2, 3, live_window, issued));
    CHECK(!lease.matches(8, 2, 4, live_window, issued)); // workspace change cancels the lease
    CHECK(!lease.matches(8, 2, 3, live_window, issued)); // switching back cannot revive it
    CHECK(lease.size() == 0);

    lease.mark(8, 2, 3, live_window, expires);
    auto replacement = std::make_shared<int>(2);
    CHECK(!lease.matches(8, 2, 3, replacement, issued)); // identity replacement cancels the lease
    CHECK(lease.size() == 0);

    {
        auto destroyed_window = std::make_shared<int>(3);
        lease.mark(9, 2, 3, destroyed_window, expires);
    }
    CHECK(!lease.matches(9, 2, 3, replacement, issued)); // weak reference expired on destruction
    CHECK(lease.size() == 0);

    lease.mark(8, 2, 3, live_window, expires);
    CHECK(!lease.matches(8, 2, 3, live_window, expires)); // timeout cancels the lease
    CHECK(lease.size() == 0);

    lease.mark(8, 2, 3, live_window, expires);
    lease.consume(8); // observed movement consumes its one-shot intent
    CHECK(!lease.matches(8, 2, 3, live_window, issued));
    lease.mark(8, 2, 3, live_window, expires);
    lease.forget(8); // host window destruction cleanup
    CHECK(lease.size() == 0);

    Observation before;
    before.monitor = 1;
    before.workspace = 1;
    before.body = {.x = 100, .y = 80, .w = 400, .h = 300};
    before.capture = {.x = 90, .y = 70, .w = 420, .h = 320};
    auto after = before;
    CHECK(!observe_motion(before, after, true, true));

    after.body.x += 30;
    after.capture.x += 30;
    auto motion = observe_motion(before, after, true, true);
    CHECK(motion && motion->translated && !motion->resized);
    CHECK(motion && motion->from_body.x == 100 && motion->body.x == 130);

    after = before;
    after.body.w += 20;
    motion = observe_motion(before, after, true, true);
    CHECK(motion && !motion->translated && motion->resized);
    after = before;
    after.capture.w += 5;
    motion = observe_motion(before, after, true, true);
    CHECK(motion && motion->capture_changed && !motion->translated && !motion->resized);

    after = before;
    after.body.x += 900;
    after.capture.x += 900;
    CHECK(!observe_motion(before, after, true, true));
    const auto SWEEP = observe_motion(before, after, true, true, true);
    CHECK(SWEEP && SWEEP->from_body.x == 100 && SWEEP->body.x == 1000);
    auto baseline = after;
    after.body.x += 30;
    after.capture.x += 30;
    CHECK(observe_motion(baseline, after, true, true));
    after = before;
    after.monitor = 2;
    after.body.x += 20;
    CHECK(!observe_motion(before, after, true, true));
    CHECK(!observe_motion(before, after, true, true, true));
    after.monitor = 1;
    after.workspace = 2;
    CHECK(!observe_motion(before, after, true, true));
    CHECK(!observe_motion(before, after, true, true, true));
    after = before;
    after.body.w = 0;
    CHECK(!observe_motion(before, after, true, true));
    after = before;
    after.capture.w = 0;
    CHECK(!observe_motion(before, after, true, true));

    after = before;
    after.workspace_moving = true;
    after.workspace_offset = {.x = 3000, .y = 0};
    motion = observe_motion(before, after, true, true);
    CHECK(motion && motion->translated && motion->workspace_moving);
    CHECK(motion && motion->body.x - motion->from_body.x == 3000);
    CHECK(!observe_motion(before, after, true, false));
    CHECK(!observe_motion(before, after, false, false));
    after.body.x += 20;
    after.capture.x += 20;
    motion = observe_motion(before, after, false, false);
    CHECK(motion && motion->body.x - motion->from_body.x == 20 && !motion->workspace_moving);
    baseline = after;
    after.workspace_offset = {};
    motion = observe_motion(baseline, after, true, true);
    CHECK(motion && motion->body.x - motion->from_body.x == -3000);

    after = before;
    after.body.x += 20;
    after.workspace_offset.y = std::numeric_limits<double>::quiet_NaN();
    CHECK(!observe_motion(before, after, true, true));
    CHECK(!observe_motion(after, before, true, true));
    CHECK(observe_motion(before, after, false, false));

    // The source box and offset are finite individually, but the translated
    // capture is not. It must not reach a style as an ordinary movement.
    after.capture.x = std::numeric_limits<double>::max();
    after.workspace_offset = {.x = std::numeric_limits<double>::max(), .y = 0};
    CHECK(!observe_motion(before, after, true, true));

    return g_failures == 0 ? 0 : 1;
}
