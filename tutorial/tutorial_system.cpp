/***************************************************************************
 *            tutorial/tutorial_system.cpp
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

/** @file tutorial/tutorial_system.cpp
 *  @brief Demonstrate System module usage.
 */

#include <cassert>
#include <iostream>
#include <string>

#include "function/symbolic_function.hpp"

#include "ariadne-system.hpp"

using namespace Ariadne;

namespace {

void section(const std::string& title) {
    std::cout << "\n== " << title << " ==\n";
}

} // namespace

int main() {
    section("Discrete modes and events");
    // A DiscreteLocation is supplied by Hybrid; a DiscreteEvent belongs to System.
    const DiscreteLocation idle(0);
    const DiscreteLocation active(1);
    const DiscreteEvent activate("activate");
    const DiscreteEvent deactivate("deactivate");

    assert(idle != active);
    assert(activate != deactivate);

    std::cout << "idle: " << idle << "\n"
              << "active: " << active << "\n"
              << "activation event: " << activate << "\n";

    section("A two-mode hybrid automaton");
    ContinuousTimeHybridAutomaton automaton;
    assert(!automaton.has_mode(idle));
    automaton.new_mode(idle);
    automaton.new_mode(active);

    assert(automaton.has_mode(idle));
    assert(automaton.has_mode(active));
    assert(automaton.locations().size() == 2u);

    // An unguarded transition has no reset: both modes have no
    // continuous state variables. No evolution is being simulated.
    automaton.new_transition(idle, activate, active);
    automaton.new_transition(active, deactivate, idle);

    section("Inspecting the transition relation");
    assert(automaton.has_transition(idle, activate));
    assert(automaton.target(idle, activate) == active);
    assert(automaton.has_transition(active, deactivate));
    assert(automaton.target(active, deactivate) == idle);

    // A missing transition leaves the location unchanged in target().
    assert(!automaton.has_transition(idle, deactivate));
    assert(automaton.target(idle, deactivate) == idle);

    std::cout << "number of modes: " << automaton.locations().size() << "\n"
              << "idle --" << activate << "--> " << automaton.target(idle, activate) << "\n"
              << "active --" << deactivate << "--> " << automaton.target(active, deactivate) << "\n";
    std::cout << "automaton: " << automaton << "\n";
    section("Continuous and discrete-time systems");
    RealVariable x("x");
    // A typed assignment list avoids ambiguous single-element brace initialization.
    List<DottedRealAssignment> dynamics;
    dynamics.append(dot(x) = -x);
    OrdinaryDifferentialAlgebraicEquation decay(dynamics);
    List<PrimedRealAssignment> updates;
    updates.append(next(x) = x / 2);
    DifferenceAlgebraicEquation contraction(updates);
    assert(decay.dimension() == 1u);
    assert(contraction.dimension() == 1u);
    std::cout << "vector field: " << decay << "\n";
    std::cout << "difference equation: " << contraction << "\n";
    section("Differential inclusion with bounded input");
    RealVariable u("u");
    DottedRealAssignments uncertain_dynamics = {dot(x) = -x + u};
    RealVariablesBox input_bounds = {-1 <= u <= 1};
    OrdinaryDifferentialAlgebraicInclusion inclusion(uncertain_dynamics, input_bounds);
    assert(inclusion.dimension() == 1u);
    assert(inclusion.number_of_inputs() == 1u);
    std::cout << "differential inclusion: " << inclusion << "\n";

    section("First-order PDE model (two spatial directions)");
    const Matrix<Real> A = Matrix<Real>::identity(2);
    const Matrix<Real> B = Matrix<Real>::identity(2);
    const DiagonalMatrix<Real> eigenvalues(Array<Real>{1, -1});
    FirstOrderPDE pde = FirstOrderPDE::homogeneous(A, 2);
    pde.add_direction(B, eigenvalues, B).add_direction(B, eigenvalues, B);
    pde.validate();
    assert(pde.number_of_components() == 2u);
    assert(pde.spatial_dimension() == 2u);
    std::cout << "PDE components: " << pde.number_of_components()
              << ", spatial directions: " << pde.spatial_dimension() << "\n";
    section("Ordinary dynamics: time, fixed parameters and variable inputs");
    RealVariable time_variable("t"), parameter("p");
    const RealVariablesBox fixed_parameters({1 <= parameter <= 2});
    const OrdinaryDifferentialAlgebraicEquation timed_equation(
        {dot(x) = -x + time_variable + parameter}, fixed_parameters, time_variable);
    const OrdinaryDifferentialAlgebraicInclusion timed_inclusion(
        {dot(x) = -x + time_variable + parameter + u}, input_bounds, fixed_parameters, time_variable);
    std::cout << "equation arguments: " << timed_equation.argument_space() << "\n";
    std::cout << "inclusion arguments: " << timed_inclusion.argument_space() << "\n";
    std::cout << "physical state dimension: " << timed_inclusion.dimension() << "\n";

    section("A system declared by an interval-Taylor multifunction");
    const BoxDomainType state_domain({
        {-1.0_x, 1.0_x}
    });
    const auto uncertain = ValidatedIntervalTaylorFunctionModel<FloatDP>::constant(
        state_domain, FloatDPUpperInterval(-1, 1, dp), ThresholdSweeper<FloatDP>(dp, 1e-12));
    const OrdinaryDifferentialAlgebraicInclusion set_valued(RealSpace({x}),
                                                            OrdinaryDifferentialAlgebraicInclusion::IntervalTaylorMultifunction({uncertain}));
    std::cout << set_valued << "\n";
    // This declares x' in [-1,1]. It neither chooses a solver nor asserts
    // that a sampled coefficient remains fixed along a trajectory.

    section("Neural feedback through ordinary symbolic assignments");
    const auto controller = make_function(NeuralParameterSnapshot(
        NeuralNetwork(1, {
                             {1, NeuralActivation::Identity}
    }),
        {2.0, 1.0}));
    // For a trained checkpoint, use load_neural_function(directory) instead.
    const auto response = Ariadne::apply(controller, RealVectorExpression({RealExpression(x)}));
    RealVariable feedback("feedback");
    const OrdinaryDifferentialAlgebraicEquation controlled(
        List<DottedRealAssignment>{dot(x) = -x + feedback},
        List<RealAssignment>{let(feedback) = response[0]});
    const Vector<FloatDPBounds> evaluation_point{FloatDPBounds(2, dp)};
    const auto controlled_value = controlled.function()(evaluation_point);
    std::cout << "controlled field at x=2: " << controlled_value << "\n";

    return 0;
}
