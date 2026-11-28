#pragma once
#include "tools/tool.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

class ToolRegistry {
public:
    ToolRegistry();
    ~ToolRegistry();

    ToolRegistry(const ToolRegistry&) = delete;
    ToolRegistry& operator=(const ToolRegistry&) = delete;

    bool add(std::unique_ptr<Tool> tool);
    Tool* find(std::string_view name) const;
    std::size_t size() const noexcept;
    void for_each(const std::function<void(const Tool&)>& fn) const;

    std::size_t bucket_count() const noexcept;
    double load_factor() const noexcept;
    std::size_t max_probe_length() const;

    static std::size_t hash(std::string_view key) noexcept;

private:
    struct Entry {
        std::string name;
        std::size_t hash;
        std::unique_ptr<Tool> tool;
    };

    static const std::size_t START_BUCKETS = 16;
    static constexpr double MAX_LOAD = 0.75;

    const Entry* find_entry(std::string_view name, std::size_t h) const;
    void grow();

    std::vector<std::vector<Entry>> buckets_;
    std::size_t count_ = 0;
};
