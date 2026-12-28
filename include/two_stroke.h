#ifndef ATG_ENGINE_SIM_TWO_STROKE_H
#define ATG_ENGINE_SIM_TWO_STROKE_H

#include "gas_system.h"
#include "part.h"
#include "units.h"

#include <vector>

// Exhaust pipe of a two-stroke engine (expansion chamber) solved as a
// one-dimensional compressible flow: the pressure waves travel along the pipe,
// are inverted by the diffuser, returned by the baffle cone and meet the
// exhaust port again. State per cell: mass, momentum, energy and mass of
// unburned mixture, multiplied by the local cross section.
class ExpansionChamber {
    public:
        struct Parameters {
            double headerDiameter = units::distance(40.0, units::mm);
            double headerLength = units::distance(270.0, units::mm);
            double diffuserLength = units::distance(290.0, units::mm);
            double bellyDiameter = units::distance(112.0, units::mm);
            double bellyLength = units::distance(90.0, units::mm);
            double baffleLength = units::distance(210.0, units::mm);
            double stingerDiameter = units::distance(22.0, units::mm);
            double stingerLength = units::distance(250.0, units::mm);
            double wallTemperature = 600.0;     // [K]
            double cellLength = units::distance(20.0, units::mm);
        };

    public:
        void initialize(const Parameters &params);

        // Advances the pipe. massFlow [kg/s] enters through the port at the
        // stagnation temperature T0; negative values leave the pipe.
        void process(double dt, double massFlow, double T0, double freshFraction);

        // Gas at the exhaust port
        double portPressure() const { return m_cells.front().p; }
        double portTemperature() const { return m_cells.front().p / (m_cells.front().rho * GasConstant); }
        double portFreshFraction() const { return m_cells.front().y; }

        // Mass flow through the open end [kg/s] and its rate of change
        double outletFlow() const { return m_outletFlow; }
        double outletFlowRate() const { return m_outletFlowRate; }

        double mass() const;
        double length() const { return m_dx * m_cells.size(); }
        double pressure(int cell) const { return m_cells[cell].p; }
        int cellCount() const { return static_cast<int>(m_cells.size()); }
        static double diameter(const Parameters &params, double x);

        static constexpr double GasConstant = 287.0;    // [J/(kg K)]
        static constexpr double Gamma = 1.33;

    protected:
        struct Cell {
            double u[4];                // mass, momentum, energy, unburned mass per length
            double rho, v, p, y;
            double area, volume;        // mean cross section, volume
            double diameter;
            double pMid;                // pressure half a step ahead
        };

        void updatePrimitives(Cell *cell) const;

        std::vector<Cell> m_cells;
        std::vector<double> m_faceArea;
        std::vector<double> m_flux;     // four values per face
        double m_dx = 0;
        double m_wallTemperature = 600.0;
        double m_outletFlow = 0;
        double m_outletFlowRate = 0;
};

// Turns a cylinder into a crankcase-scavenged two-stroke: the piston uncovers
// the exhaust and transfer ports, the mixture enters the crankcase through a
// reed valve and is compressed there by the underside of the piston.
class TwoStroke : public Part {
    public:
        struct Parameters {
            double exhaustPortOpens = units::angle(82.0, units::deg);       // after TDC
            double transferPortOpens = units::angle(115.0, units::deg);     // after TDC
            double exhaustPortWidth = units::distance(42.0, units::mm);
            double transferPortWidth = units::distance(78.0, units::mm);    // all ports together
            double portDischarge = 0.7;

            double crankcaseCompression = 1.4;      // volume at TDC / volume at BDC
            double reedFlowRate = GasSystem::k_carb(180.0);
            double reedStiffness = units::pressure(0.05, units::bar);       // fully open at this pressure difference

            // 0: the fresh charge mixes at once with the burned gas,
            // 1: it pushes the burned gas out without mixing
            double scavenging = 0.75;

            // Exhaust power valve: below this speed the exhaust port opens
            // later, by this height (0: no power valve)
            double powerValveSpeed = 0.0;
            double powerValveHeight = 0.0;

            // Sound: share of the outlet flow's rate of change (what an open
            // pipe radiates) relative to the flow itself
            double radiation = 0.5;

            // Sound: packed silencer at the end of the pipe, which absorbs
            // everything above this frequency (0: no silencer)
            double silencerCutoff = 0.0;

            // Sound: share of the flow through the reed valve, heard through
            // the airbox (0: exhaust only). The pipe sends the lowest
            // harmonics back to the engine; the intake is what carries them.
            double intakeSound = 0.0;

            ExpansionChamber::Parameters pipe;
        };

        struct Geometry {
            double bore;
            double crankThrow;
            double rodLength;
            GasSystem::Model model = GasSystem::Model::Legacy;
            const thermo::FuelDefinition *fuel = nullptr;
            GasSystem::Mix freshMix;
        };

    public:
        TwoStroke() { /* void */ }
        virtual ~TwoStroke() { /* void */ }

        void setParameters(const Parameters &params) { m_params = params; }
        void initialize(const Geometry &geometry);
        virtual void destroy() { /* void */ }

        // One fluid step. pistonDepth: distance of the piston below TDC,
        // engineSpeed [rad/s]. Returns the moles that entered the cylinder
        // through the transfer ports; the exhaust flow is in exhaustFlow().
        double process(
            double dt,
            double pistonDepth,
            double engineSpeed,
            GasSystem *intakeRunner,
            GasSystem *cylinder);

        double exhaustPortArea() const { return m_exhaustArea; }
        double transferPortArea() const { return m_transferArea; }
        double exhaustFlow() const { return m_exhaustFlow; }
        double crankcasePressure() const { return m_crankcase.pressure(); }
        double crankcaseVolume(double pistonDepth) const;
        double stroke() const { return 2 * m_geometry.crankThrow; }
        double pistonDepthAt(double angleAfterTdc) const;

        // Signal radiated by the open end, on the scale of a gauge pressure
        double soundPressure() const { return m_soundPressure; }

        const ExpansionChamber &pipe() const { return m_pipe; }
        const GasSystem &crankcase() const { return m_crankcase; }

    protected:
        double freshFraction(const GasSystem &system) const;
        double radiatedPressure() const;
        static double exchange(GasSystem *from, GasSystem *to, double k_flow, double dt);

        Parameters m_params;
        Geometry m_geometry;
        GasSystem m_crankcase;
        ExpansionChamber m_pipe;

        double m_exhaustDepth = 0;
        double m_transferDepth = 0;
        double m_exhaustArea = 0;
        double m_transferArea = 0;
        double m_exhaustFlow = 0;
        double m_intakeFlow = 0;      // [kg/s]
        double m_soundPressure = 0;

        // The pipe advances every other fluid step
        double m_pendingTime = 0;
        double m_pendingMass = 0;
        double m_pendingEnthalpy = 0;
        double m_pendingFresh = 0;
        int m_substep = 0;

        double m_silencer[2] = { 0, 0 };
        double m_airbox[2] = { 0, 0 };
};

#endif /* ATG_ENGINE_SIM_TWO_STROKE_H */
