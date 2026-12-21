#pragma once

#include "Oryx/Game/IState.h"
#include "Oryx/Game/Outcome.h"
#include "Oryx/Strategy/Observability/Decision.h"

namespace oryx
{

// Provided through Context::provide<IDecisionObserver>(); never in required_capabilities().
class IDecisionObserver
{
public:
    virtual ~IDecisionObserver() = default;

    virtual void on_decision(const IState& state, const Decision& decision) = 0;
    // A new match is about to be decided; decisions that follow belong to it.
    virtual void on_match_start() {}
    // The match reached a terminal state; no further decisions belong to it.
    virtual void on_match_end(const Outcome& outcome) { (void)outcome; }
    // The last move of the running match was taken back.
    virtual void on_undo() {}
};

} // namespace oryx
