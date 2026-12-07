#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include "core/tools/tool.hpp"
#include "core/tools/tool_registry.hpp"

// One instance of every tool, made from the rows of kToolInfos. Tools may keep
// state between events (a shape tool's preview), so they live as long as the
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

    // Changes whenever any tool's preview changes (the sum wraps harmlessly:
    // compare with !=, never <). It sums ALL tools, not just the selected one:
    // a gesture goes on with the tool it started with even if another tool is
    // selected in the middle of it, and its preview must keep repainting.
    unsigned previewRevision() const
    {
        unsigned sum = 0;
        for (const std::unique_ptr<Tool>& tool : tools_)
            sum += tool->previewRevision();
        return sum;
    }

private:
    std::array<std::unique_ptr<Tool>, kToolCount> tools_;
};
