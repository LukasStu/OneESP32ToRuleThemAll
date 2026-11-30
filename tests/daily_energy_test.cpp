#include <cassert>
#include <cstdint>

#include "../src/daily_energy.h"

static DailyEnergyCounterState with_baseline(const std::uint32_t total_wh) {
    DailyEnergyCounterState state;
    state.last_total_wh = total_wh;
    state.has_baseline = true;
    return state;
}

int main() {
    assert(is_valid_daily_wh_remainder(0.0f));
    assert(is_valid_daily_wh_remainder(999.0f));
    assert(!is_valid_daily_wh_remainder(1000.0f));
    assert(!is_valid_daily_wh_remainder(-1.0f));

    {
        auto state = with_baseline(3990U);
        auto update = update_daily_energy_counter(state, 3972U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        assert(update.delta_wh == 0U);
        assert(state.last_total_wh == 3990U);

        update = update_daily_energy_counter(state, 5302U);
        assert(update.event == DailyEnergyEvent::DropRecovered);
        assert(update.delta_wh == 1312U);
        assert(state.last_total_wh == 5302U);
    }

    {
        auto state = with_baseline(3390U);
        std::uint32_t daily_total_wh = 3390U;

        auto update = update_daily_energy_counter(state, 3372U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        daily_total_wh += update.delta_wh;
        assert(daily_total_wh == 3390U);

        update = update_daily_energy_counter(state, 5302U);
        daily_total_wh += update.delta_wh;
        assert(update.event == DailyEnergyEvent::DropRecovered);
        assert(daily_total_wh == 5302U);
    }

    {
        auto state = with_baseline(4010U);
        auto update = update_daily_energy_counter(state, 3990U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        assert(update.delta_wh == 0U);

        update = update_daily_energy_counter(state, 4030U);
        assert(update.event == DailyEnergyEvent::DropRecovered);
        assert(update.delta_wh == 20U);
        assert(state.last_total_wh == 4030U);
    }

    {
        auto state = with_baseline(6957U);
        std::uint32_t daily_total_wh = 0U;
        auto update = update_daily_energy_counter(state, 0U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        daily_total_wh += update.delta_wh;
        assert(daily_total_wh == 0U);

        update = update_daily_energy_counter(state, 0U);
        assert(update.event == DailyEnergyEvent::DropPending);
        daily_total_wh += update.delta_wh;
        assert(daily_total_wh == 0U);

        update = update_daily_energy_counter(state, 1706U);
        assert(update.event == DailyEnergyEvent::ResetConfirmed);
        daily_total_wh += update.delta_wh;
        assert(daily_total_wh == 1706U);
        assert(state.last_total_wh == 1706U);

        update = update_daily_energy_counter(state, 1850U);
        assert(update.event == DailyEnergyEvent::Increased);
        assert(update.delta_wh == 144U);
    }

    {
        auto state = with_baseline(6957U);
        auto update = update_daily_energy_counter(state, 1750U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        assert(update.delta_wh == 0U);

        update = update_daily_energy_counter(state, 1900U);
        assert(update.event == DailyEnergyEvent::ResetConfirmed);
        assert(update.delta_wh == 1900U);
        assert(state.last_total_wh == 1900U);
    }

    {
        auto state = with_baseline(10000U);
        auto update = update_daily_energy_counter(state, 3000U);
        assert(update.event == DailyEnergyEvent::DropStarted);
        assert(update.delta_wh == 0U);

        update = update_daily_energy_counter(state, 2900U);
        assert(update.event == DailyEnergyEvent::DropPending);
        assert(update.delta_wh == 0U);
        assert(state.last_total_wh == 10000U);

        update = update_daily_energy_counter(state, 10000U);
        assert(update.event == DailyEnergyEvent::DropRecovered);
        assert(update.delta_wh == 0U);
    }
}
