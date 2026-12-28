#include "../include/two_stroke.h"

#include "../include/constants.h"
#include "../include/utilities.h"

#include <algorithm>
#include <cmath>

namespace {
    constexpr double Ambient = units::pressure(1.0, units::atm);
    constexpr double AmbientTemperature = 298.15;
    constexpr double GammaMinusOne = ExpansionChamber::Gamma - 1;

    // Brings a mass flow to the scale of the gauge pressure in a four-stroke
    // engine's exhaust runner
    constexpr double SoundScale = 1.0E6;

    double minmod(double a, double b) {
        if (a * b <= 0) return 0;
        return (std::abs(a) < std::abs(b)) ? a : b;
    }
}

double ExpansionChamber::diameter(const Parameters &p, double x) {
    if (x < p.headerLength) return p.headerDiameter;
    x -= p.headerLength;
    if (x < p.diffuserLength) {
        return p.headerDiameter + (p.bellyDiameter - p.headerDiameter) * x / p.diffuserLength;
    }

    x -= p.diffuserLength;
    if (x < p.bellyLength) return p.bellyDiameter;
    x -= p.bellyLength;
    if (x < p.baffleLength) {
        return p.bellyDiameter + (p.stingerDiameter - p.bellyDiameter) * x / p.baffleLength;
    }

    return p.stingerDiameter;
}

void ExpansionChamber::initialize(const Parameters &params) {
    const double length =
        params.headerLength + params.diffuserLength + params.bellyLength
        + params.baffleLength + params.stingerLength;
    const int n = std::max(8, static_cast<int>(std::round(length / params.cellLength)));

    m_dx = length / n;
    m_wallTemperature = params.wallTemperature;
    m_cells.resize(n);
    m_faceArea.resize(n + 1);
    m_flux.assign(4 * (n + 1), 0.0);
    m_outletFlow = m_outletFlowRate = 0;

    for (int i = 0; i <= n; ++i) {
        const double d = diameter(params, i * m_dx);
        m_faceArea[i] = constants::pi * d * d / 4;
    }

    for (int i = 0; i < n; ++i) {
        Cell &c = m_cells[i];
        c.area = (m_faceArea[i] + m_faceArea[i + 1]) / 2;
        c.volume = c.area * m_dx;
        c.diameter = std::sqrt(4 * c.area / constants::pi);

        const double rho = Ambient / (GasConstant * params.wallTemperature);
        c.u[0] = rho * c.area;
        c.u[1] = 0;
        c.u[2] = Ambient / GammaMinusOne * c.area;
        c.u[3] = 0;
        updatePrimitives(&c);
    }
}

void ExpansionChamber::updatePrimitives(Cell *c) const {
    c->rho = std::max(c->u[0] / c->area, 0.01);
    c->v = clamp(c->u[1] / (c->rho * c->area), -1500.0, 1500.0);
    c->p = std::max(
        GammaMinusOne * (c->u[2] / c->area - 0.5 * c->rho * c->v * c->v),
        0.05 * Ambient);
    c->y = clamp(c->u[3] / (c->rho * c->area), 0.0, 1.0);

    c->u[0] = c->rho * c->area;
    c->u[1] = c->u[0] * c->v;
    c->u[2] = (c->p / GammaMinusOne + 0.5 * c->rho * c->v * c->v) * c->area;
    c->u[3] = c->u[0] * c->y;
}

double ExpansionChamber::mass() const {
    double m = 0;
    for (const Cell &c : m_cells) m += c.u[0] * m_dx;
    return m;
}

void ExpansionChamber::process(double dt, double massFlow, double T0, double freshFraction) {
    const int n = static_cast<int>(m_cells.size());
    struct State { double rho, v, p, y; };

    // Harten-Lax-van Leer flux between two states
    auto riemann = [](const State &l, const State &r, double area, double *f) {
        const double cl = std::sqrt(Gamma * l.p / l.rho), cr = std::sqrt(Gamma * r.p / r.rho);
        const double sl = std::min(l.v - cl, r.v - cr), sr = std::max(l.v + cl, r.v + cr);

        const double el = l.p / GammaMinusOne + 0.5 * l.rho * l.v * l.v;
        const double er = r.p / GammaMinusOne + 0.5 * r.rho * r.v * r.v;
        const double ul[3] = { l.rho, l.rho * l.v, el }, ur[3] = { r.rho, r.rho * r.v, er };
        const double fl[3] = { ul[1], ul[1] * l.v + l.p, (el + l.p) * l.v };
        const double fr[3] = { ur[1], ur[1] * r.v + r.p, (er + r.p) * r.v };

        if (sl >= 0) for (int k = 0; k < 3; ++k) f[k] = fl[k] * area;
        else if (sr <= 0) for (int k = 0; k < 3; ++k) f[k] = fr[k] * area;
        else {
            const double inv = 1 / (sr - sl);
            for (int k = 0; k < 3; ++k) {
                f[k] = (sr * fl[k] - sl * fr[k] + sl * sr * (ur[k] - ul[k])) * inv * area;
            }
        }

        f[3] = f[0] * ((f[0] > 0) ? l.y : r.y);
    };

    // Linear reconstruction inside of the cells, advanced by half a step
    // (MUSCL-Hancock): second order in space and time
    auto edges = [&](int i, State *left, State *right) {
        Cell &c = m_cells[i];
        State s = { c.rho, c.v, c.p, c.y };
        double rho = 0, v = 0, p = 0;
        if (i > 0 && i < n - 1) {
            const Cell &a = m_cells[i - 1], &b = m_cells[i + 1];
            rho = 0.5 * minmod(c.rho - a.rho, b.rho - c.rho);
            v = 0.5 * minmod(c.v - a.v, b.v - c.v);
            p = 0.5 * minmod(c.p - a.p, b.p - c.p);

            const double r = dt / m_dx;
            const double widening = c.v * (m_faceArea[i + 1] - m_faceArea[i]) / (2 * c.area);
            s.rho -= r * (c.v * rho + c.rho * (v + widening));
            s.v -= r * (c.v * v + p / c.rho);
            s.p -= r * (c.v * p + Gamma * c.p * (v + widening));
            s.rho = std::max(s.rho, 0.5 * c.rho);
            s.p = std::max(s.p, 0.5 * c.p);
        }

        c.pMid = s.p;
        *left = { s.rho - rho, s.v - v, s.p - p, s.y };
        *right = { s.rho + rho, s.v + v, s.p + p, s.y };
    };

    // Port: the flow is given, the wall carries the pressure of the first cell
    {
        const Cell &c = m_cells.front();
        const double T = (massFlow >= 0) ? T0 : portTemperature();
        m_flux[0] = massFlow;
        m_flux[1] = c.p * m_faceArea[0] + massFlow * ((massFlow < 0) ? c.v : massFlow / (c.rho * c.area));
        m_flux[2] = massFlow * Gamma / GammaMinusOne * GasConstant * T;
        m_flux[3] = massFlow * ((massFlow >= 0) ? freshFraction : c.y);
    }

    State left, right, previous;
    edges(0, &left, &previous);
    for (int i = 1; i < n; ++i) {
        edges(i, &left, &right);
        riemann(previous, left, m_faceArea[i], &m_flux[4 * i]);
        previous = right;
    }

    // Open end at ambient pressure
    {
        const Cell &c = m_cells.back();
        const State inside = { c.rho, c.v, c.p, c.y }, outside = { c.rho, c.v, Ambient, c.y };
        double *f = &m_flux[4 * n];
        riemann(inside, outside, m_faceArea[n], f);
        if (f[0] < 0) {
            // Cold air comes in
            f[2] = f[0] * Gamma / GammaMinusOne * GasConstant * AmbientTemperature;
            f[3] = 0;
        }
    }

    for (int i = 0; i < n; ++i) {
        Cell &c = m_cells[i];
        const double *in = &m_flux[4 * i], *out = &m_flux[4 * (i + 1)];
        const double r = dt / m_dx;
        c.u[0] += r * (in[0] - out[0]);
        c.u[1] += r * (in[1] - out[1] + c.pMid * (m_faceArea[i + 1] - m_faceArea[i]));
        c.u[2] += r * (in[2] - out[2]);
        c.u[3] += r * (in[3] - out[3]);

        // Wall friction and heat exchange (Reynolds analogy)
        const double rate = 0.02 * std::abs(c.v) / c.diameter * dt;
        const double T = c.p / (c.rho * GasConstant);
        c.u[1] /= 1 + 0.5 * rate;
        c.u[2] += c.u[0] * GasConstant / GammaMinusOne * (m_wallTemperature - T) * (rate + 4.0 * dt);
        updatePrimitives(&c);
    }

    const double flow = m_flux[4 * n];
    const double rate = (flow - m_outletFlow) / dt;
    m_outletFlowRate += (rate - m_outletFlowRate) * std::min(1.0, dt / 2.0E-5);
    m_outletFlow = flow;
}

double TwoStroke::pistonDepthAt(double angle) const {
    const double r = m_geometry.crankThrow, l = m_geometry.rodLength;
    const double s = r * std::sin(angle);
    return r + l - r * std::cos(angle) - std::sqrt(l * l - s * s);
}

double TwoStroke::crankcaseVolume(double depth) const {
    const double area = constants::pi * m_geometry.bore * m_geometry.bore / 4;
    const double clearance = area * stroke() / std::max(m_params.crankcaseCompression - 1, 0.05);
    return clearance + area * (stroke() - depth);
}

void TwoStroke::initialize(const Geometry &geometry) {
    m_geometry = geometry;
    m_exhaustDepth = pistonDepthAt(m_params.exhaustPortOpens);
    m_transferDepth = pistonDepthAt(m_params.transferPortOpens);

    m_crankcase.setModel(geometry.model, geometry.fuel);
    m_crankcase.initialize(Ambient, crankcaseVolume(0), AmbientTemperature, geometry.freshMix);
    m_pipe.initialize(m_params.pipe);
    m_substep = 0;
    m_silencer[0] = m_silencer[1] = m_airbox[0] = m_airbox[1] = m_soundPressure = m_intakeFlow = 0;
    m_pendingTime = m_pendingMass = m_pendingEnthalpy = m_pendingFresh = 0;
}

double TwoStroke::freshFraction(const GasSystem &system) const {
    const double fresh = m_geometry.freshMix.p_o2;
    return (fresh > 0) ? clamp(system.mix().p_o2 / fresh, 0.0, 1.0) : 0.0;
}

double TwoStroke::exchange(GasSystem *a, GasSystem *b, double k_flow, double dt) {
    if (k_flow <= 0) return 0;

    const double Pa = a->pressure(), Pb = b->pressure();
    GasSystem *from = (Pa >= Pb) ? a : b, *to = (Pa >= Pb) ? b : a;
    const double hcr = from->heatCapacityRatio();
    const double limit = std::pow(2 / (hcr + 1), hcr / (hcr - 1));
    const double choked = std::sqrt(hcr) * std::pow(2 / (hcr + 1), (hcr + 1) / (2 * (hcr - 1)));
    const double rate = GasSystem::flowRate(
        k_flow, from->pressure(), to->pressure(), from->temperature(), to->temperature(), hcr, limit, choked);

    // Never past the point where the pressures are equal
    const double equal = std::abs(from->pressureEquilibriumMaxFlow(to));
    const double n = std::min({ rate * dt, 0.5 * equal, 0.2 * from->n() });
    if (!(n > 0)) return 0;

    const double T = from->temperature();
    const GasSystem::Mix mix = from->mix();
    if (from->isEngineering()) {
        from->vent(n);
        to->inject(n, T, mix);
    }
    else {
        // The gas carries its enthalpy
        const double h = from->kineticEnergyPerMol() + constants::R * T;
        from->loseN(n, h);
        to->gainN(n, h, mix);
    }

    return (from == a) ? n : -n;
}

double TwoStroke::process(
    double dt, double depth, double engineSpeed, GasSystem *runner, GasSystem *cylinder)
{
    m_crankcase.setVolume(crankcaseVolume(depth));

    // The crankcase stays close to the temperature of its walls
    m_crankcase.changeEnergy(
        m_crankcase.heatCapacity() * (330.0 - m_crankcase.temperature()) * std::min(1.0, 15.0 * dt));

    const double molarMass = cylinder->molarMass();
    const double areaToK = m_params.portDischarge / std::sqrt(molarMass);

    double exhaustDepth = m_exhaustDepth;
    if (m_params.powerValveHeight > 0 && m_params.powerValveSpeed > 0) {
        const double closed = clamp(1 - (engineSpeed - m_params.powerValveSpeed) / (0.1 * m_params.powerValveSpeed));
        exhaustDepth += closed * m_params.powerValveHeight;
    }

    // Ports have rounded corners: the width builds up over the first millimeters
    auto portArea = [](double open, double width) {
        if (open <= 0) return 0.0;
        constexpr double Corner = units::distance(4.0, units::mm);
        return width * ((open < Corner) ? open * (0.5 + 0.5 * open / Corner) : open);
    };
    m_exhaustArea = portArea(depth - exhaustDepth, m_params.exhaustPortWidth);
    m_transferArea = portArea(depth - m_transferDepth, m_params.transferPortWidth);

    // Reed valve: opens with the pressure difference, closes against backflow
    m_intakeFlow = 0;
    const double suction = runner->pressure() - m_crankcase.pressure();
    if (suction > 0) {
        const double open = std::min(1.0, suction / m_params.reedStiffness);
        m_intakeFlow =
            exchange(runner, &m_crankcase, m_params.reedFlowRate * open, dt) * molarMass / dt;
    }

    const double transferred = exchange(&m_crankcase, cylinder, m_transferArea * areaToK, dt);

    // Exhaust port: nozzle between the cylinder and the first cell of the pipe
    const double P = cylinder->pressure(), T = cylinder->temperature();
    const double Pp = m_pipe.portPressure(), Tp = m_pipe.portTemperature();
    const double hcr = cylinder->heatCapacityRatio();
    double n = 0, fresh = 0;
    if (m_exhaustArea > 0) {
        const double limit = std::pow(2 / (hcr + 1), hcr / (hcr - 1));
        const double choked = std::sqrt(hcr) * std::pow(2 / (hcr + 1), (hcr + 1) / (2 * (hcr - 1)));
        n = dt * GasSystem::flowRate(m_exhaustArea * areaToK, P, Pp, T, Tp, hcr, limit, choked);
        n = clamp(n, -0.1 * cylinder->n(), 0.1 * cylinder->n());

        if (n > 0) {
            const double f = freshFraction(*cylinder);
            if (cylinder->isEngineering()) {
                cylinder->vent(n);
                fresh = f;
            }
            else {
                cylinder->loseN(n, cylinder->kineticEnergyPerMol() + constants::R * T);

                // The burned gas leaves first; the fresh charge that stays
                // behind raises the purity of the cylinder
                fresh = f * (1 - m_params.scavenging * (1 - f));
                const double gain = std::min(n * (f - fresh) / cylinder->n(), 1 - f);
                GasSystem::Mix mix = cylinder->mix();
                const GasSystem::Mix &pure = m_geometry.freshMix;
                const double keep = (f < 1) ? (1 - f - gain) / (1 - f) : 1.0;
                mix.p_fuel = pure.p_fuel + (mix.p_fuel - pure.p_fuel) * keep;
                mix.p_o2 = pure.p_o2 + (mix.p_o2 - pure.p_o2) * keep;
                mix.p_inert = 1 - mix.p_fuel - mix.p_o2;
                cylinder->changeMix(mix);
            }
        }
        else if (n < 0) {
            const double y = m_pipe.portFreshFraction();
            GasSystem::Mix mix;
            mix.p_fuel = y * m_geometry.freshMix.p_fuel;
            mix.p_o2 = y * m_geometry.freshMix.p_o2;
            mix.p_inert = 1 - mix.p_fuel - mix.p_o2;
            fresh = y;
            if (cylinder->isEngineering()) cylinder->inject(-n, Tp, mix);
            else {
                const double e = GasSystem::kineticEnergyPerMol(Tp, cylinder->degreesOfFreedom());
                cylinder->gainN(-n, e + constants::R * Tp, mix);
            }
        }
    }

    m_exhaustFlow = n;

    const double mass = n * molarMass;
    m_pendingTime += dt;
    m_pendingMass += mass;
    m_pendingEnthalpy += mass * T;
    m_pendingFresh += mass * fresh;
    if (++m_substep >= 2) {
        const bool out = m_pendingMass > 0;
        m_pipe.process(
            m_pendingTime,
            m_pendingMass / m_pendingTime,
            out ? clamp(m_pendingEnthalpy / m_pendingMass, 200.0, 4000.0) : T,
            out ? clamp(m_pendingFresh / m_pendingMass, 0.0, 1.0) : 0.0);
        m_pendingTime = m_pendingMass = m_pendingEnthalpy = m_pendingFresh = 0;
        m_substep = 0;
    }

    m_soundPressure = radiatedPressure();
    if (m_params.silencerCutoff > 0) {
        const double a = 1 - std::exp(-2 * constants::pi * m_params.silencerCutoff * dt);
        m_silencer[0] += a * (m_soundPressure - m_silencer[0]);
        m_silencer[1] += a * (m_silencer[0] - m_silencer[1]);
        m_soundPressure = m_silencer[1];
    }

    if (m_params.intakeSound > 0) {
        // The airbox lets little through above 350 Hz
        const double a = 1 - std::exp(-2 * constants::pi * 350.0 * dt);
        m_airbox[0] += a * (m_intakeFlow - m_airbox[0]);
        m_airbox[1] += a * (m_airbox[0] - m_airbox[1]);
        m_soundPressure -= m_params.intakeSound * SoundScale * m_airbox[1];
    }

    return transferred;
}

double TwoStroke::radiatedPressure() const {
    // 2 kHz is where both shares are equally strong
    constexpr double Omega = 2 * constants::pi * 2000.0;
    return SoundScale * (
        (1 - m_params.radiation) * m_pipe.outletFlow()
        + m_params.radiation * m_pipe.outletFlowRate() / Omega);
}
