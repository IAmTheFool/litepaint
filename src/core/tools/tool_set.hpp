#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include "core/tools/tool.hpp"
#include "core/tools/tool_registry.hpp"

// One instance of every tool, made from the rows of kToolInfos. Tools may keep
// state between events (a shape tool's painter), so they live as long as the
// app, not per gesture. The instances are on the heap, so a Tool& stays valid
// when the ToolSet is moved. Move-only.
class ToolSet
{
public:
    ToolSet()
    {
        for (const ToolInfo& info : kToolInfos)
            tools_[static_cast<std::size_t>(info.id)] = info.make();
    }

    // The tool for `id`; the pen for a value that is not a tool (ToolId::Count).
    Tool& get(ToolId id)
    {
        const std::size_t i = static_cast<std::size_t>(id);
        return *tools_[i < kToolCount ? i : 0];
    }

    // Puts another tool in a slot (tests use it to watch the lifecycle calls).
    void replace(ToolId id, std::unique_ptr<Tool> tool)
    {
        const std::size_t i = static_cast<std::size_t>(id);
        if (i < kToolCount && tool)
            tools_[i] = std::move(tool);
    }

private:
    std::array<std::unique_ptr<Tool>, kToolCount> tools_;
};
