#pragma once
#include <chrono>
#include <string>
#include <utility>

// A short-lived message (open/save results) that fades by itself.
class Notice
{
public:
    void set(std::string text, std::chrono::seconds ttl = std::chrono::seconds(4))
    {
        text_ = std::move(text);
        until_ = Clock::now() + ttl;
    }

    // The message while it is fresh, otherwise an empty string.
    std::string current() const
    {
        return !text_.empty() && Clock::now() < until_ ? text_ : std::string{};
    }

private:
    using Clock = std::chrono::steady_clock;
    std::string text_;
    Clock::time_point until_{};
};
