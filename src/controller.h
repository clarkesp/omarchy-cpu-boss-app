#pragma once

// Keeps the package under a temperature by moving one limit (watts on
// machines with a power cap, MHz otherwise) between a floor and a ceiling.
//
// It is a plain step controller rather than anything clever: over the limit
// it steps down, well over it steps down hard, and once the package has
// cooled a few degrees below the limit it creeps back up. The gap between
// the two thresholds keeps it from hunting back and forth every tick.
class Controller {
public:
    struct Steps {
        double down = 1;       // over the limit
        double downHard = 3;   // three or more degrees over
        double up = 0.5;       // cooled down
    };

    void configure(double floor, double ceiling, Steps steps);

    // Feeds one temperature reading, returns the limit to apply now.
    double update(double temperature, int limit);

    double value() const { return m_value; }
    double ceiling() const { return m_ceiling; }
    // True while the controller is holding the CPU below the user's ceiling.
    bool holding() const { return m_value < m_ceiling - 1e-6; }

    // Back to the ceiling, for when the service is switched on again.
    void reset() { m_value = m_ceiling; }

    static constexpr int HardMargin = 3;
    static constexpr int CoolMargin = 4;

private:
    double m_floor = 0;
    double m_ceiling = 0;
    double m_value = 0;
    Steps m_steps;
};
