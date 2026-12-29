#include <gtest/gtest.h>

#include "../include/constants.h"
#include "../include/two_stroke.h"
#include "../include/units.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

    constexpr double Atm = units::pressure(1.0, units::atm);

    // 125 cc kart engine, 54 x 54.5 mm
    class TwoStrokeTest : public ::testing::Test {
    protected:
        void SetUp() override {
            m_geometry.bore = units::distance(54, units::mm);
            m_geometry.crankThrow = units::distance(54.5 / 2, units::mm);
            m_geometry.rodLength = units::distance(105, units::mm);
            m_geometry.freshMix.p_fuel = 1 / 26.0;
            m_geometry.freshMix.p_o2 = 5 / 26.0;
            m_geometry.freshMix.p_inert = 20 / 26.0;
        }

        double area() const { return constants::pi * m_geometry.bore * m_geometry.bore / 4; }

        TwoStroke::Geometry m_geometry;
        TwoStroke::Parameters m_params;
        TwoStroke m_engine;
    };

} /* namespace */

TEST(ExpansionChamberTests, GasAtRestStaysAtRest) {
    ExpansionChamber pipe;
    pipe.initialize(ExpansionChamber::Parameters());
    const double mass = pipe.mass();

    for (int i = 0; i < 5000; ++i) pipe.process(1E-5, 0.0, 300.0, 0.0);

    EXPECT_NEAR(pipe.mass(), mass, mass * 1E-6);
    EXPECT_NEAR(pipe.outletFlow(), 0.0, 1E-9);
    for (int i = 0; i < pipe.cellCount(); ++i) EXPECT_NEAR(pipe.pressure(i), Atm, 1.0);
}

TEST(ExpansionChamberTests, MassIsConserved) {
    ExpansionChamber pipe;
    pipe.initialize(ExpansionChamber::Parameters());

    const double dt = 1E-5;
    double expected = pipe.mass();
    for (int i = 0; i < 3000; ++i) {
        const double in = 0.05 * std::max(0.0, std::sin(2 * constants::pi * 170.0 * i * dt));
        pipe.process(dt, in, 1200.0, 0.0);
        expected += dt * (in - pipe.outletFlow());
    }

    EXPECT_NEAR(pipe.mass(), expected, expected * 1E-6);
}

TEST(ExpansionChamberTests, DiffuserReturnsSuctionAndBafflePressure) {
    // The pulse has to come back from the diffuser as a rarefaction and from
    // the baffle cone as a compression, each after its travel time
    ExpansionChamber::Parameters params;
    ExpansionChamber pipe;
    pipe.initialize(params);

    const double c = std::sqrt(
        ExpansionChamber::Gamma * ExpansionChamber::GasConstant * params.wallTemperature);
    const double baffle = params.headerLength + params.diffuserLength + params.bellyLength;

    const double dt = 5E-6;
    double lowest = Atm, highest = 0, lowestTime = 0, highestTime = 0;
    for (int i = 0; i * dt < 6E-3; ++i) {
        const double t = i * dt;
        pipe.process(dt, (t < 4E-4) ? 0.02 : 0.0, 600.0, 0.0);
        const double p = pipe.portPressure();
        if (t > 8E-4 && t < 2 * baffle / c && p < lowest) { lowest = p; lowestTime = t; }
        if (t > 2 * baffle / c && p > highest) { highest = p; highestTime = t; }
    }

    EXPECT_LT(lowest, Atm - 1000.0);
    EXPECT_GT(highest, Atm + 1000.0);
    EXPECT_GT(lowestTime, 2 * params.headerLength / c);
    EXPECT_LT(highestTime, 2 * (baffle + params.baffleLength) / c + 1.5E-3);
}

TEST(ExpansionChamberTests, ProfileIsContinuous) {
    const ExpansionChamber::Parameters params;
    const double length = params.headerLength + params.diffuserLength
        + params.bellyLength + params.baffleLength + params.stingerLength;
    double previous = ExpansionChamber::diameter(params, 0);
    EXPECT_DOUBLE_EQ(previous, params.headerDiameter);
    for (double x = 0; x < length; x += 1E-4) {
        const double d = ExpansionChamber::diameter(params, x);
        EXPECT_NEAR(d, previous, 2E-4);
        previous = d;
    }
    EXPECT_DOUBLE_EQ(previous, params.stingerDiameter);
}

TEST_F(TwoStrokeTest, PistonAndCrankcaseGeometry) {
    m_engine.setParameters(m_params);
    m_engine.initialize(m_geometry);

    EXPECT_NEAR(m_engine.pistonDepthAt(0), 0.0, 1E-12);
    EXPECT_NEAR(m_engine.pistonDepthAt(constants::pi), m_engine.stroke(), 1E-12);

    const double top = m_engine.crankcaseVolume(0);
    const double bottom = m_engine.crankcaseVolume(m_engine.stroke());
    EXPECT_NEAR(top / bottom, m_params.crankcaseCompression, 1E-9);
    EXPECT_NEAR(top - bottom, area() * m_engine.stroke(), 1E-12);
}

TEST_F(TwoStrokeTest, ExhaustOpensBeforeTransferAndPowerValveDelaysIt) {
    m_params.powerValveHeight = units::distance(3, units::mm);
    m_params.powerValveSpeed = units::rpm(8000);
    m_engine.setParameters(m_params);
    m_engine.initialize(m_geometry);

    GasSystem runner, cylinder;
    const double volume = area() * m_engine.stroke();
    runner.initialize(Atm, volume, 300.0, m_geometry.freshMix);
    cylinder.initialize(Atm, volume, 300.0, m_geometry.freshMix);

    auto areas = [&](double depth, double rpm) {
        m_engine.process(1E-7, depth, units::rpm(rpm), &runner, &cylinder);
        return std::make_pair(m_engine.exhaustPortArea(), m_engine.transferPortArea());
    };

    EXPECT_EQ(areas(0, 12000), std::make_pair(0.0, 0.0));

    const double between = m_engine.pistonDepthAt(
        (m_params.exhaustPortOpens + m_params.transferPortOpens) / 2);
    const auto fast = areas(between, 12000), slow = areas(between, 3000);
    EXPECT_GT(fast.first, 0.0);
    EXPECT_EQ(fast.second, 0.0);
    EXPECT_LT(slow.first, fast.first);

    EXPECT_GT(areas(m_engine.stroke(), 12000).second, 0.0);
}

TEST_F(TwoStrokeTest, CrankcasePumpsFreshChargeIntoTheCylinder) {
    m_params.intakeSound = 1.0;
    m_params.silencerCutoff = 4000;
    m_engine.setParameters(m_params);
    m_engine.initialize(m_geometry);

    const double chamber = units::volume(10.5, units::cc);
    GasSystem runner, cylinder;
    runner.initialize(Atm, units::volume(1.0, units::L), 300.0, m_geometry.freshMix);
    cylinder.initialize(Atm, chamber, 600.0);

    // Motored for ten revolutions
    const double dt = 1E-5, speed = units::rpm(6000);
    double lowest = Atm, highest = Atm, transferred = 0, loudest = 0;
    for (double angle = 0; angle < 20 * constants::pi; angle += speed * dt) {
        const double depth = m_engine.pistonDepthAt(angle);
        cylinder.setVolume(chamber + area() * depth);
        transferred += m_engine.process(dt, depth, speed, &runner, &cylinder);
        lowest = std::min(lowest, m_engine.crankcasePressure());
        highest = std::max(highest, m_engine.crankcasePressure());
        loudest = std::max(loudest, std::abs(m_engine.soundPressure()));

        ASSERT_TRUE(std::isfinite(cylinder.pressure()));
        ASSERT_TRUE(std::isfinite(m_engine.soundPressure()));
        ASSERT_GT(cylinder.n(), 0.0);
    }

    // The piston's underside sucks the charge in and pushes it out again
    EXPECT_LT(lowest, 0.99 * Atm);
    EXPECT_GT(highest, 1.05 * Atm);
    EXPECT_GT(transferred, 0.0);
    EXPECT_GT(loudest, 0.0);
    // The cylinder started with air: fuel can only have come through the ports
    EXPECT_GT(cylinder.mix().p_fuel, 0.3 * m_geometry.freshMix.p_fuel);
}
