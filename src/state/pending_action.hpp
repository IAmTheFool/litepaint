#pragma once
#include <functional>
#include <utility>

// An action that waits for the user's answer to "Save changes?".
//
// request() runs the action now when there is nothing to lose. Otherwise it
// holds it, and the answer calls proceed() (Save that worked, or Don't save) or
// cancel() (Cancel). A newer request replaces one that is still waiting: the
// last request wins, so closing the window is never swallowed by an earlier
// question.
class PendingAction
{
public:
    void request(bool needsAsking, std::function<void()> action)
    {
        if (!needsAsking)
        {
            action();
            return;
        }
        action_ = std::move(action);
    }

    bool waiting() const { return static_cast<bool>(action_); }

    // Runs the held action, if any. It is released first, so the action itself
    // may call request() again.
    void proceed()
    {
        std::function<void()> action = std::move(action_);
        action_ = nullptr;
        if (action)
            action();
    }

    void cancel() { action_ = nullptr; }

private:
    std::function<void()> action_;
};
