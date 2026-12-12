/***************************************************************************
 *            tests/test_neural_system.cpp
 *
 *  Copyright  2026  Luca Geretti
 *
 ****************************************************************************/

/*
 *  This file is part of Ariadne System.
 *
 *  Ariadne System is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Ariadne System is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Ariadne System. If not, see <https://www.gnu.org/licenses/>.
 */

/** @file tests/test_neural_system.cpp
 *  @brief Integration of retained neural functions into symbolic systems.
 */

#include "function/symbolic_function.hpp"
#include "logging/test_runner.hpp"

#include "ariadne-system.hpp"
#include "ariadne-testing.hpp"

using namespace Ariadne;

class TestNeuralSystem : public Testing::ContextFixture {
  public:
    using ContextFixture::ContextFixture;

    Void test_chained_neural_auxiliary_assignments() {
        RealVariable x("x"), y("y"), a("a"), b("b"), u("u"), v("v");
        const auto network = make_function(NeuralParameterSnapshot(
            NeuralNetwork(1, {
                                 {2, NeuralActivation::Identity}
        }),
            {2.0, -3.0, 1.0, 0.0}));
        const auto response = Ariadne::apply(network, RealVectorExpression({RealExpression(b)}));
        ARIADNE_TESTING_PROVE(response.is_application());
        const List<RealAssignment> forward{
            let(a) = x + 1, let(b) = 2 * a,
            let(u) = response[0], let(v) = response[1]};
        const List<RealAssignment> backward{
            let(v) = response[1], let(u) = response[0],
            let(b) = 2 * a, let(a) = x + 1};
        const List<DottedRealAssignment> dynamics{
            dot(x) = u + v, dot(y) = u - v};
        const List<PrimedRealAssignment> updates{
            prime(x) = u, prime(y) = v};
        const Vector<FloatDPBounds> point{FloatDPBounds(2, dp), FloatDPBounds(0, dp)};
        const RealSpace space({x, y});

        for (const auto& auxiliary: {forward, backward}) {
            const OrdinaryDifferentialAlgebraicEquation equation(dynamics, auxiliary);
            const auto field = equation.function()(point);
            ARIADNE_TESTING_EXPECT_SAME(field[0], FloatDPBounds(-5, dp));
            ARIADNE_TESTING_EXPECT_SAME(field[1], FloatDPBounds(31, dp));
            const auto outputs = equation.auxiliary_function()(point);
            const auto auxiliary_space = equation.auxiliary_space();
            ARIADNE_TESTING_EXPECT_SAME(outputs[auxiliary_space.index(a)], FloatDPBounds(3, dp));
            ARIADNE_TESTING_EXPECT_SAME(outputs[auxiliary_space.index(b)], FloatDPBounds(6, dp));
            ARIADNE_TESTING_EXPECT_SAME(outputs[auxiliary_space.index(u)], FloatDPBounds(13, dp));
            ARIADNE_TESTING_EXPECT_SAME(outputs[auxiliary_space.index(v)], FloatDPBounds(-18, dp));

            const DifferenceAlgebraicEquation mapping(updates, auxiliary);
            const auto reset = mapping.function()(point);
            ARIADNE_TESTING_EXPECT_SAME(reset[0], FloatDPBounds(13, dp));
            ARIADNE_TESTING_EXPECT_SAME(reset[1], FloatDPBounds(-18, dp));

            const auto guard = make_constraint_function(space, auxiliary, u >= 0, Sign::POSITIVE);
            const auto reference = make_constraint_function(
                space, List<RealAssignment>{}, 4 * (x + 1) + 1 >= 0, Sign::POSITIVE);
            ARIADNE_TESTING_EXPECT_SAME(guard(point), reference(point));
        }
    }

    Void test_neural_bounds_at_large_preactivation() {
        // The native validated softplus path avoids the overflow of a
        // naive log(1+exp(x)) numerical implementation.
        RealVariable x("x"), u("u");
        const auto network = make_function(NeuralParameterSnapshot(
            NeuralNetwork(1, {
                                 {1, NeuralActivation::Softplus}
        }),
            {1.0, 0.0}));
        const auto response = Ariadne::apply(network, RealVectorExpression({RealExpression(x)}));
        const OrdinaryDifferentialAlgebraicEquation equation(
            List<DottedRealAssignment>{dot(x) = u},
            List<RealAssignment>{let(u) = response[0]});
        const Vector<FloatDPBounds> point{FloatDPBounds(1000, dp)};
        const auto result = equation.function()(point);
        const auto native = network(point);
        ARIADNE_TESTING_EXPECT_SAME(result[0], native[0]);
        ARIADNE_TESTING_PROVE(result[0].lower_raw().get_d() >= 999.0);
        ARIADNE_TESTING_PROVE(result[0].upper_raw().get_d() <= 1001.0);
    }
};

int main(int argc, char** argv) {
    ARIADNE_TESTING_SUITE("neural_system");
    ARIADNE_TESTING_ADD_TEST(TestNeuralSystem, test_chained_neural_auxiliary_assignments);
    ARIADNE_TESTING_ADD_TEST(TestNeuralSystem, test_neural_bounds_at_large_preactivation);
    return Testing::run_logging_suite(ariadne_test_suite, argc, argv);
}
