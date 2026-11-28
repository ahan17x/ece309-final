#include "tools/tool_registry.h"

#include <cstdint>
#include <utility>

ToolRegistry::ToolRegistry() {
    buckets_.resize(START_BUCKETS);
}

ToolRegistry::~ToolRegistry() {}

std::size_t ToolRegistry::hash(std::string_view key) noexcept {
    std::uint64_t h = 1469598103934665603ULL;
    for (std::size_t i = 0; i < key.size(); i++) {
        h = h ^ static_cast<unsigned char>(key[i]);
        h = h * 1099511628211ULL;
    }
    return static_cast<std::size_t>(h);
}

const ToolRegistry::Entry* ToolRegistry::find_entry(std::string_view name, std::size_t h) const {
    const std::vector<Entry>& bucket = buckets_[h % buckets_.size()];
    for (std::size_t i = 0; i < bucket.size(); i++) {
        if (bucket[i].hash == h && bucket[i].name == name) {
            return &bucket[i];
        }
    }
    return nullptr;
}

void ToolRegistry::grow() {
    std::vector<std::vector<Entry>> bigger(buckets_.size() * 2);
    for (std::size_t b = 0; b < buckets_.size(); b++) {
        for (std::size_t i = 0; i < buckets_[b].size(); i++) {
            Entry& e = buckets_[b][i];
            bigger[e.hash % bigger.size()].push_back(std::move(e));
        }
    }
    buckets_ = std::move(bigger);
}

bool ToolRegistry::add(std::unique_ptr<Tool> tool) {
    if (tool == nullptr) return false;

    std::string name = tool->name();
    std::size_t h = hash(name);
    if (find_entry(name, h) != nullptr) return false;

    double new_load = static_cast<double>(count_ + 1) / static_cast<double>(buckets_.size());
    if (new_load > MAX_LOAD) {
        grow();
    }

    Entry e;
    e.name = name;
    e.hash = h;
    e.tool = std::move(tool);
    buckets_[h % buckets_.size()].push_back(std::move(e));
    count_++;
    return true;
}

Tool* ToolRegistry::find(std::string_view name) const {
    const Entry* e = find_entry(name, hash(name));
    if (e == nullptr) return nullptr;
    return e->tool.get();
}

std::size_t ToolRegistry::size() const noexcept {
    return count_;
}

void ToolRegistry::for_each(const std::function<void(const Tool&)>& fn) const {
    for (std::size_t b = 0; b < buckets_.size(); b++) {
        for (std::size_t i = 0; i < buckets_[b].size(); i++) {
            fn(*buckets_[b][i].tool);
        }
    }
}

std::size_t ToolRegistry::bucket_count() const noexcept {
    return buckets_.size();
}

double ToolRegistry::load_factor() const noexcept {
    return static_cast<double>(count_) / static_cast<double>(buckets_.size());
}

std::size_t ToolRegistry::max_probe_length() const {
    std::size_t longest = 0;
    for (std::size_t b = 0; b < buckets_.size(); b++) {
        if (buckets_[b].size() > longest) {
            longest = buckets_[b].size();
        }
    }
    return longest;
}
