#include <cstdio>
#include <exception>
#include "app/app.hpp"

int main()
{
    // A failure to start (no display, no GPU context) ends with a message and
    // an exit code, not with std::terminate and a core dump.
    try
    {
        App app;
        return app.run();
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "litepaint: %s\n", e.what());
    }
    catch (...)
    {
        std::fprintf(stderr, "litepaint: unknown error\n");
    }
    return 1;
}
