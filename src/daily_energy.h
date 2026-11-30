#ifndef DAILY_ENERGY_H
#define DAILY_ENERGY_H

#include <cstdint>

enum class DailyEnergyEvent : std::uint8_t {
    Increased,
    DropStarted,
    DropPending,
    DropRecovered,
    ResetConfirmed,
};

struct DailyEnergyCounterState {
    std::uint32_t last_total_wh{0};
    std::uint32_t reset_candidate_wh{0};
    bool has_baseline{false};
    bool reset_pending{false};
    bool low_reset_candidate{false};
};

struct DailyEnergyUpdate {
    DailyEnergyEvent event;
    std::uint32_t delta_wh;
};

inline bool is_valid_daily_wh_remainder(const float wh) {
    return wh >= 0.0f && wh < 1000.0f;
}

inline DailyEnergyUpdate update_daily_energy_counter(DailyEnergyCounterState& state, const std::uint32_t total_wh) {
    if (!state.has_baseline) {
        state.last_total_wh = total_wh;
        state.has_baseline = true;
        return {DailyEnergyEvent::Increased, 0U};
    }

    if (total_wh >= state.last_total_wh) {
        const auto delta = total_wh - state.last_total_wh;
        const auto event = state.reset_pending ? DailyEnergyEvent::DropRecovered : DailyEnergyEvent::Increased;
        state.last_total_wh = total_wh;
        state.reset_candidate_wh = 0U;
        state.reset_pending = false;
        state.low_reset_candidate = false;
        return {event, delta};
    }

    const auto low_reset_limit = state.last_total_wh / 2U;
    if (!state.reset_pending) {
        state.reset_pending = true;
        state.reset_candidate_wh = total_wh;
        state.low_reset_candidate = total_wh <= low_reset_limit;
        return {DailyEnergyEvent::DropStarted, 0U};
    }

    if (total_wh < state.reset_candidate_wh) {
        state.reset_candidate_wh = total_wh;
        if (total_wh <= low_reset_limit) {
            state.low_reset_candidate = true;
        }
        return {DailyEnergyEvent::DropPending, 0U};
    }

    if (!state.low_reset_candidate && total_wh <= low_reset_limit) {
        state.low_reset_candidate = true;
        state.reset_candidate_wh = total_wh;
        return {DailyEnergyEvent::DropPending, 0U};
    }

    if (state.low_reset_candidate && total_wh > state.reset_candidate_wh && total_wh <= low_reset_limit) {
        state.last_total_wh = total_wh;
        state.reset_candidate_wh = 0U;
        state.reset_pending = false;
        state.low_reset_candidate = false;
        return {DailyEnergyEvent::ResetConfirmed, total_wh};
    }

    if (total_wh > state.reset_candidate_wh) {
        state.reset_candidate_wh = total_wh;
    }
    return {DailyEnergyEvent::DropPending, 0U};
}

#endif
