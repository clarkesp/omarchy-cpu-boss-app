#include "controller.h"

#include <algorithm>

void Controller::configure(double floor, double ceiling, Steps steps)
{
    const bool first = m_ceiling == 0;
    m_floor = std::min(floor, ceiling);
    m_steps = steps;
    // Raising the ceiling lets the controller climb to it on its own once it
    // is cool; lowering it takes effect at once.
    m_ceiling = ceiling;
    if (first)
        m_value = ceiling;
    m_value = std::clamp(m_value, m_floor, m_ceiling);
}

double Controller::update(double temperature, int limit)
{
    if (temperature < 0)
        return m_value;
    if (temperature >= limit + HardMargin)
        m_value -= m_steps.downHard;
    else if (temperature >= limit)
        m_value -= m_steps.down;
    else if (temperature <= limit - CoolMargin)
        m_value += m_steps.up;
    m_value = std::clamp(m_value, m_floor, m_ceiling);
    return m_value;
}
