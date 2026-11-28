#include "tools/workspace.h"

#include <string>

namespace fs = std::filesystem;

bool Workspace::resolve(std::string_view user_path, fs::path* out, std::string* reason) const {
    std::string path_str(user_path);
    if (path_str.empty()) {
        *reason = "empty path";
        return false;
    }
    if (path_str.find('\0') != std::string::npos) {
        *reason = "path contains a NUL byte";
        return false;
    }

    fs::path p(path_str);
    if (p.is_absolute() || p.has_root_path()) {
        *reason = "absolute paths are not allowed; use a path relative to the workspace";
        return false;
    }

    fs::path clean = p.lexically_normal();
    if (!clean.empty() && *clean.begin() == "..") {
        *reason = "path escapes the workspace: " + path_str;
        return false;
    }

    if (clean.empty() || clean == ".") {
        *out = root();
    } else {
        *out = root() / clean;
    }
    return true;
}
