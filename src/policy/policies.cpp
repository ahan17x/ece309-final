// src/policy/policies.cpp — YOU IMPLEMENT. Spec §5.2.

#include "policy/policies.h"

#include <string>
#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs)
    : programs_(programs.begin(), programs.end()) {}

Decision AllowlistPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program) > 0) {
        return Decision::allow("'" + req.program + "' is on the allowlist", name());
    }
    return Decision::deny("'" + req.program + "' is not on the allowlist", name());
}

ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    std::string line = req.command_line();
    for (std::size_t i = 0; i < patterns_.size(); i++) {
        const std::string& p = patterns_[i];
        if (p.empty()) continue;   // empty pattern matches everything, skip it
        if (line.find(p) != std::string::npos) {
            return Decision::deny("command contains forbidden pattern \"" + p + "\"", name());
        }
    }
    return Decision::allow("no forbidden patterns", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs) {
    for (const std::string& prog : programs) {
        programs_.insert(prog);
    }
}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program) > 0) {
        return Decision::ask("'" + req.program + "' needs confirmation", name());
    }
    return Decision::allow("no confirmation needed", name());
}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest& req) {
    (void)req;
    double now = clock_.now_seconds();

    // exactly window_ old counts as expired, thats why its >=
    while (!times_.empty() && now - times_.front() >= window_) {
        times_.pop();
    }

    if (times_.size() >= max_) {
        return Decision::deny("rate limit: " + std::to_string(max_) + " commands per " +
                                  std::to_string(window_) + " s",
                              name());
    }
    times_.push(now);
    return Decision::allow("under the rate limit", name());
}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }
