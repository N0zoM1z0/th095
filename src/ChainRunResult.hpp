#pragma once

namespace th095
{

// RunCalcChain returns the number of jobs run, or one of these.
enum ChainRunResult
{
    CHAIN_RUN_EXIT_REQUESTED = 0,
    CHAIN_RUN_ERROR_EXIT = -1,
};

} // namespace th095
