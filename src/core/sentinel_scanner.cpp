#include "core/sentinel_scanner.h"
#include <stdexcept>
#include <utility>

SentinelScanner::SentinelScanner(std::string sentinel) : sentinel_(std::move(sentinel)) {
    if (sentinel_.empty()) {
        throw std::invalid_argument("SentinelScanner: sentinel can't be empty");
    }
}

SentinelScanner::Out SentinelScanner::feed(std::string_view chunk) {
    std::string text = pending_ + std::string(chunk);
    pending_ = "";

    Out result;
    std::size_t pos = text.find(sentinel_);
    if (pos != std::string::npos) {
        result.safe_text = text.substr(0, pos);
        result.sentinel_found = true;
        return result;
    }

    std::size_t keep = 0;
    for (std::size_t len = sentinel_.size() - 1; len > 0; len--) {
        if (len <= text.size() && text.compare(text.size() - len, len, sentinel_, 0, len) == 0) {
            keep = len;
            break;
        }
    }

    pending_ = text.substr(text.size() - keep);
    result.safe_text = text.substr(0, text.size() - keep);
    result.sentinel_found = false;
    return result;
}

SentinelScanner::Out SentinelScanner::flush() {
    Out result;
    result.safe_text = pending_;
    result.sentinel_found = false;
    pending_ = "";
    return result;
}
