/***************************************************************************
 *            python/bindings/system_submodule.cpp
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

/** @file python/bindings/system_submodule.cpp
 *  @brief Expose System classes and functions to Python.
 */

#include <vector>

#include "pybind11.hpp"
#include "system/continuous_time_hybrid_automaton.hpp"
#include "system/difference_algebraic_equation.hpp"
#include "system/difference_algebraic_inclusion.hpp"
#include "system/discrete_event.hpp"
#include "system/discrete_time_hybrid_automaton.hpp"
#include "system/first_order_pde.hpp"
#include "system/odae.hpp"
#include "system/odai.hpp"

#include "function-utilities.hpp"

using namespace Ariadne;

namespace {
void export_interval_taylor_fields(pybind11::module& module) {
    using Scalar = ValidatedIntervalTaylorFunctionModel<FloatDP>;
    using Field = OrdinaryDifferentialAlgebraicInclusion::IntervalTaylorMultifunction;
    using ScalarPatch = ScaledFunctionPatch<ValidatedIntervalTaylorModel<FloatDP>>;
    pybind11::class_<Scalar>(module, "ValidatedIntervalTaylorFunctionModelDP")
        .def_static("constant", [](const BoxDomainType& domain, const FloatDPUpperInterval& value) {
            return Scalar(Scalar::constant(domain, value, ThresholdSweeper<FloatDP>(dp, 1e-12)));
        })
        .def_static("coordinate", [](const BoxDomainType& domain, SizeType index) {
            return Scalar(Scalar::coordinate(domain, index, ThresholdSweeper<FloatDP>(dp, 1e-12)));
        })
        .def("__add__", [](const Scalar& a, const Scalar& b) { return Scalar(a + b); })
        .def("__sub__", [](const Scalar& a, const Scalar& b) { return Scalar(a - b); })
        .def("__mul__", [](const Scalar& a, const Scalar& b) { return Scalar(a * b); })
        .def("__neg__", [](const Scalar& a) { return Scalar(-a); });
    pybind11::class_<Field>(module, "ValidatedVectorIntervalTaylorFunctionModelDP")
        .def(pybind11::init([](const std::vector<Scalar>& components) {
            if (components.empty())
                throw std::invalid_argument("A vector interval field needs at least one component");
            const Vector<ScalarPatch> patches(components.size(), [&](SizeType i) { return ScalarPatch(components[i]); });
            return Field(patches);
        }))
        .def("domain", &Field::domain)
        .def("argument_size", &Field::argument_size)
        .def("result_size", &Field::result_size)
        .def("evaluate", [](const Field& field, const BoxDomainType& states) {
            if (states.dimension() != field.argument_size() || not definitely(subset(states, field.domain()))) {
                throw std::invalid_argument("Interval field evaluation is outside its declared domain");
            }
            const Vector<FloatDPBounds> arguments(states.dimension(), [&](SizeType i) {
                return FloatDPBounds(states[i].lower_bound(), states[i].upper_bound());
            });
            return field(arguments);
        });
}
void export_first_order_pde(pybind11::module& module) {
    using Coefficients = std::vector<Matrix<Real>>;
    using Diagonals = std::vector<Vector<Real>>;
    // The existing RealVector binding represents the diagonal entries.
    // Convert to the native diagonal matrix only at the API boundary.
    pybind11::class_<FirstOrderPDE>(module, "FirstOrderPDE")
        .def(pybind11::init<const Matrix<Real>&, const EffectiveVectorMultivariateFunction&>(),
             pybind11::arg("mass_matrix"), pybind11::arg("source"))
        .def(pybind11::init([](const Matrix<Real>& mass_matrix, const Coefficients& spatial_matrices,
                               const Diagonals& eigenvalues, const Coefficients& eigenvectors,
                               const EffectiveVectorMultivariateFunction& source) {
                 return FirstOrderPDE(
                     mass_matrix, Array<Matrix<Real>>(spatial_matrices.begin(), spatial_matrices.end()),
                     Array<DiagonalMatrix<Real>>(eigenvalues.size(), [&](SizeType i) {
                         return DiagonalMatrix<Real>(eigenvalues[i]);
                     }),
                     Array<Matrix<Real>>(eigenvectors.begin(), eigenvectors.end()), source);
             }),
             pybind11::arg("mass_matrix"), pybind11::arg("spatial_matrices"),
             pybind11::arg("eigenvalues"), pybind11::arg("eigenvectors"), pybind11::arg("source"))
        .def_static("homogeneous", &FirstOrderPDE::homogeneous,
                    pybind11::arg("mass_matrix"), pybind11::arg("spatial_dimensions"))
        .def("add_direction", [](FirstOrderPDE& pde, const Matrix<Real>& spatial_matrix,
                                 const Vector<Real>& eigenvalues, const Matrix<Real>& eigenvectors) -> FirstOrderPDE& {
            return pde.add_direction(spatial_matrix, DiagonalMatrix<Real>(eigenvalues), eigenvectors);
        }, pybind11::arg("spatial_matrix"), pybind11::arg("eigenvalues"),
           pybind11::arg("eigenvectors"), pybind11::return_value_policy::reference_internal)
        .def("validate", &FirstOrderPDE::validate)
        .def("number_of_components", &FirstOrderPDE::number_of_components)
        .def("spatial_dimension", &FirstOrderPDE::spatial_dimension)
        .def("mass_matrix", &FirstOrderPDE::mass_matrix, pybind11::return_value_policy::copy)
        .def("spatial_matrices", [](const FirstOrderPDE& pde) {
            const auto& matrices = pde.spatial_matrices();
            return Coefficients(matrices.begin(), matrices.end());
        })
        .def("characteristic_values", [](const FirstOrderPDE& pde) {
            Diagonals result;
            for (const auto& diagonal: pde.characteristic_values())
                result.push_back(diagonal.diagonal());
            return result;
        })
        .def("characteristic_transformations", [](const FirstOrderPDE& pde) {
            const auto& matrices = pde.characteristic_transformations();
            return Coefficients(matrices.begin(), matrices.end());
        })
        .def("source", &FirstOrderPDE::source, pybind11::return_value_policy::copy);
}
} // namespace

void system_submodule(pybind11::module& module) {
    export_first_order_pde(module);
    export_interval_taylor_fields(module);
    pybind11::class_<DiscreteEvent> event_class(module, "DiscreteEvent");
    event_class.def(pybind11::init<>());
    event_class.def(pybind11::init<const StringType&>());
    event_class.def("name", &DiscreteEvent::name);
    event_class.def("__eq__", [](const DiscreteEvent& a, const DiscreteEvent& b) { return a == b; });
    event_class.def("__ne__", [](const DiscreteEvent& a, const DiscreteEvent& b) { return a != b; });
    event_class.def("__str__", &__cstr__<DiscreteEvent>);
    event_class.def("__repr__", &__cstr__<DiscreteEvent>);

    pybind11::class_<OrdinaryDifferentialAlgebraicInclusion> inclusion_class(module, "OrdinaryDifferentialAlgebraicInclusion");
    inclusion_class.def(pybind11::init([](
                                           const std::vector<DottedRealAssignment>& dynamics, const RealVariablesBox& inputs) {
        DottedRealAssignments assignments;
        for (const auto& equation: dynamics) {
            assignments.append(equation);
        }
        return OrdinaryDifferentialAlgebraicInclusion(assignments, inputs);
    }));
    inclusion_class.def(pybind11::init([](const std::vector<DottedRealAssignment>& dynamics,
                                          const RealVariablesBox& inputs, const RealVariablesBox& parameters, std::optional<RealVariable> time) {
                            return OrdinaryDifferentialAlgebraicInclusion(DottedRealAssignments(dynamics), inputs, parameters, time);
                        }),
                        pybind11::arg("dynamics"), pybind11::arg("inputs"), pybind11::arg("constant_parameters") = RealVariablesBox(), pybind11::arg("time") = pybind11::none());
    inclusion_class.def(pybind11::init<const RealSpace&, const OrdinaryDifferentialAlgebraicInclusion::IntervalTaylorMultifunction&>());
    inclusion_class.def("state_space", &OrdinaryDifferentialAlgebraicInclusion::state_space, pybind11::return_value_policy::copy);
    inclusion_class.def("argument_space", &OrdinaryDifferentialAlgebraicInclusion::argument_space, pybind11::return_value_policy::copy);
    inclusion_class.def("parameter_space", &OrdinaryDifferentialAlgebraicInclusion::parameter_space, pybind11::return_value_policy::copy);
    inclusion_class.def("constant_parameter_domain", &OrdinaryDifferentialAlgebraicInclusion::constant_parameter_domain, pybind11::return_value_policy::copy);
    inclusion_class.def("has_explicit_time", &OrdinaryDifferentialAlgebraicInclusion::has_explicit_time);
    inclusion_class.def("time_variable", &OrdinaryDifferentialAlgebraicInclusion::time_variable, pybind11::return_value_policy::copy);
    inclusion_class.def("has_input_function", &OrdinaryDifferentialAlgebraicInclusion::has_input_function);
    inclusion_class.def("function", &OrdinaryDifferentialAlgebraicInclusion::function, pybind11::return_value_policy::copy);
    inclusion_class.def("inputs", &OrdinaryDifferentialAlgebraicInclusion::inputs, pybind11::return_value_policy::copy);
    inclusion_class.def("interval_taylor_multifunction", &OrdinaryDifferentialAlgebraicInclusion::interval_taylor_multifunction, pybind11::return_value_policy::copy);
    inclusion_class.def("dimension", &OrdinaryDifferentialAlgebraicInclusion::dimension);
    inclusion_class.def("number_of_inputs", &OrdinaryDifferentialAlgebraicInclusion::number_of_inputs);
    inclusion_class.def("is_input_affine", &OrdinaryDifferentialAlgebraicInclusion::is_input_affine);
    inclusion_class.def("is_input_additive", &OrdinaryDifferentialAlgebraicInclusion::is_input_additive);
    inclusion_class.def("__str__", &__cstr__<OrdinaryDifferentialAlgebraicInclusion>);

    pybind11::enum_<EventKind>(module, "EventKind")
        .value("INVARIANT", EventKind::INVARIANT)
        .value("PROGRESS", EventKind::PROGRESS)
        .value("PERMISSIVE", EventKind::PERMISSIVE)
        .value("URGENT", EventKind::URGENT)
        .value("IMPACT", EventKind::IMPACT);
    pybind11::class_<ContinuousTimeHybridAutomaton> automaton_class(module, "ContinuousTimeHybridAutomaton");
    automaton_class.def(pybind11::init<>());
    automaton_class.def("new_mode", [](ContinuousTimeHybridAutomaton& a, DiscreteLocation q) { a.new_mode(q); });
    automaton_class.def("new_mode", [](ContinuousTimeHybridAutomaton& a, DiscreteLocation q,
                                       const std::vector<DottedRealAssignment>& dynamics) {
        a.new_mode(q, List<DottedRealAssignment>(dynamics));
    });
    automaton_class.def("new_mode", [](ContinuousTimeHybridAutomaton& automaton, DiscreteLocation location,
                                       const OrdinaryDifferentialAlgebraicEquation& equation) {
        automaton.new_mode(location, equation);
    });
    automaton_class.def("new_mode", [](ContinuousTimeHybridAutomaton& automaton, DiscreteLocation location,
                                       const OrdinaryDifferentialAlgebraicInclusion& inclusion) {
        automaton.new_mode(location, inclusion);
    });
    automaton_class.def("new_invariant", &ContinuousTimeHybridAutomaton::new_invariant);
    automaton_class.def("new_guard", &ContinuousTimeHybridAutomaton::new_guard);
    automaton_class.def("new_transition", [](ContinuousTimeHybridAutomaton& automaton, DiscreteLocation source, DiscreteEvent event, DiscreteLocation target, const std::vector<PrimedRealAssignment>& reset, ContinuousPredicate guard, EventKind kind) { automaton.new_transition(source, event, target, List<PrimedRealAssignment>(reset), guard, kind); }, pybind11::arg("source"), pybind11::arg("event"), pybind11::arg("target"), pybind11::arg("reset"), pybind11::arg("guard"), pybind11::arg("kind"));
    automaton_class.def("continuous_state_space", &ContinuousTimeHybridAutomaton::continuous_state_space);
    automaton_class.def("event_kind", &ContinuousTimeHybridAutomaton::event_kind);
    automaton_class.def("has_mode", &ContinuousTimeHybridAutomaton::has_mode);
    // Expose the unguarded discrete transition overload, with no reset.
    // This form is intended for systems without continuous state variables.
    automaton_class.def("new_transition",
                        [](ContinuousTimeHybridAutomaton& a, DiscreteLocation source, DiscreteEvent event, DiscreteLocation target) {
                            a.new_transition(source, event, target);
                        });
    automaton_class.def("has_transition", &ContinuousTimeHybridAutomaton::has_transition);
    automaton_class.def("target", &ContinuousTimeHybridAutomaton::target);
    automaton_class.def("number_of_modes",
                        [](const ContinuousTimeHybridAutomaton& a) { return a.locations().size(); });
    automaton_class.def("__str__", &__cstr__<ContinuousTimeHybridAutomaton>);
    automaton_class.def("__repr__", &__cstr__<ContinuousTimeHybridAutomaton>);

    // Construct system models from the symbolic assignments already bound by
    // symbolic_submodule.  The vector conversion is handled by pybind11.
    pybind11::class_<OrdinaryDifferentialAlgebraicEquation> odae_class(module, "OrdinaryDifferentialAlgebraicEquation");
    odae_class.def(pybind11::init([](const std::vector<DottedRealAssignment>& dynamics) {
        return OrdinaryDifferentialAlgebraicEquation(List<DottedRealAssignment>(dynamics));
    }));
    odae_class.def(pybind11::init([](const std::vector<DottedRealAssignment>& dynamics,
                                     const RealVariablesBox& parameters, std::optional<RealVariable> time, const std::vector<RealAssignment>& auxiliary) {
                       return OrdinaryDifferentialAlgebraicEquation(List<DottedRealAssignment>(dynamics), parameters, time, List<RealAssignment>(auxiliary));
                   }),
                   pybind11::arg("dynamics"), pybind11::arg("constant_parameters") = RealVariablesBox(), pybind11::arg("time") = pybind11::none(), pybind11::arg("auxiliary") = std::vector<RealAssignment>());
    odae_class.def(pybind11::init([](const std::vector<DottedRealAssignment>& dynamics, const std::vector<RealAssignment>& auxiliary) {
        return OrdinaryDifferentialAlgebraicEquation(List<DottedRealAssignment>(dynamics), List<RealAssignment>(auxiliary));
    }));
    odae_class.def("state_space", &OrdinaryDifferentialAlgebraicEquation::state_space);
    odae_class.def("argument_space", &OrdinaryDifferentialAlgebraicEquation::argument_space, pybind11::return_value_policy::copy);
    odae_class.def("auxiliary_space", &OrdinaryDifferentialAlgebraicEquation::auxiliary_space);
    odae_class.def("parameter_space", &OrdinaryDifferentialAlgebraicEquation::parameter_space, pybind11::return_value_policy::copy);
    odae_class.def("constant_parameter_domain", &OrdinaryDifferentialAlgebraicEquation::constant_parameter_domain, pybind11::return_value_policy::copy);
    odae_class.def("has_explicit_time", &OrdinaryDifferentialAlgebraicEquation::has_explicit_time);
    odae_class.def("time_variable", &OrdinaryDifferentialAlgebraicEquation::time_variable, pybind11::return_value_policy::copy);
    odae_class.def("function", &OrdinaryDifferentialAlgebraicEquation::function, pybind11::return_value_policy::copy);
    odae_class.def("auxiliary_function", &OrdinaryDifferentialAlgebraicEquation::auxiliary_function, pybind11::return_value_policy::copy);
    odae_class.def("dimension", &OrdinaryDifferentialAlgebraicEquation::dimension);
    odae_class.def("__str__", &__cstr__<OrdinaryDifferentialAlgebraicEquation>);

    pybind11::class_<DifferenceAlgebraicEquation> difference_equation_class(module, "DifferenceAlgebraicEquation");
    difference_equation_class.def(pybind11::init([](const std::vector<PrimedRealAssignment>& updates) {
        return DifferenceAlgebraicEquation(List<PrimedRealAssignment>(updates));
    }));
    difference_equation_class.def(pybind11::init([](const std::vector<PrimedRealAssignment>& updates,
                                                    const std::vector<RealAssignment>& auxiliary) {
        return DifferenceAlgebraicEquation(List<PrimedRealAssignment>(updates),
                                           List<RealAssignment>(auxiliary));
    }));
    difference_equation_class.def("dimension", &DifferenceAlgebraicEquation::dimension);
    difference_equation_class.def("state_space", &DifferenceAlgebraicEquation::state_space);
    difference_equation_class.def("auxiliary_space", &DifferenceAlgebraicEquation::auxiliary_space);
    difference_equation_class.def("function", &DifferenceAlgebraicEquation::function,
                                  pybind11::return_value_policy::copy);
    difference_equation_class.def("__str__", &__cstr__<DifferenceAlgebraicEquation>);

    pybind11::class_<DifferenceAlgebraicInclusion>(module, "DifferenceAlgebraicInclusion")
        .def(pybind11::init([](const std::vector<PrimedRealAssignment>& updates, const RealVariablesBox& inputs) {
                 return DifferenceAlgebraicInclusion(List<PrimedRealAssignment>(updates), inputs);
             }),
             pybind11::arg("updates"), pybind11::arg("inputs"))
        .def(pybind11::init([](const std::vector<PrimedRealAssignment>& updates,
                               const std::vector<RealAssignment>& auxiliary, const RealVariablesBox& inputs) {
                 return DifferenceAlgebraicInclusion(List<PrimedRealAssignment>(updates), List<RealAssignment>(auxiliary), inputs);
             }),
             pybind11::arg("updates"), pybind11::arg("auxiliary"), pybind11::arg("inputs"))
        .def("dimension", &DifferenceAlgebraicInclusion::dimension)
        .def("number_of_inputs", &DifferenceAlgebraicInclusion::number_of_inputs)
        .def("state_space", &DifferenceAlgebraicInclusion::state_space, pybind11::return_value_policy::copy)
        .def("auxiliary_space", &DifferenceAlgebraicInclusion::auxiliary_space, pybind11::return_value_policy::copy)
        .def("input_space", &DifferenceAlgebraicInclusion::input_space, pybind11::return_value_policy::copy)
        .def("argument_space", &DifferenceAlgebraicInclusion::argument_space, pybind11::return_value_policy::copy)
        .def("inputs", &DifferenceAlgebraicInclusion::inputs, pybind11::return_value_policy::copy)
        .def("function", &DifferenceAlgebraicInclusion::function, pybind11::return_value_policy::copy)
        .def("auxiliary_function", &DifferenceAlgebraicInclusion::auxiliary_function, pybind11::return_value_policy::copy)
        .def("__str__", &__cstr__<DifferenceAlgebraicInclusion>);

    pybind11::enum_<DiscreteTimeTransitionKind>(module, "DiscreteTimeTransitionKind")
        .value("URGENT", DiscreteTimeTransitionKind::URGENT)
        .value("PERMISSIVE", DiscreteTimeTransitionKind::PERMISSIVE);
    pybind11::class_<DiscreteTimeHybridAutomaton>(module, "DiscreteTimeHybridAutomaton")
        .def(pybind11::init<>())
        .def("new_mode", pybind11::overload_cast<DiscreteLocation, const DifferenceAlgebraicEquation&>(&DiscreteTimeHybridAutomaton::new_mode))
        .def("new_mode", pybind11::overload_cast<DiscreteLocation, const DifferenceAlgebraicInclusion&>(&DiscreteTimeHybridAutomaton::new_mode))
        .def("new_urgent_transition", [](DiscreteTimeHybridAutomaton& automaton, DiscreteLocation source,
                                         DiscreteEvent event, DiscreteLocation target,
                                         const std::vector<PrimedRealAssignment>& reset, ContinuousPredicate guard) {
            automaton.new_urgent_transition(source, event, target, List<PrimedRealAssignment>(reset), guard);
        })
        .def("new_permissive_transition", [](DiscreteTimeHybridAutomaton& automaton, DiscreteLocation source, DiscreteEvent event, DiscreteLocation target, const std::vector<PrimedRealAssignment>& reset, ContinuousPredicate guard, ContinuousPredicate invariant) {
            automaton.new_permissive_transition(source, event, target, List<PrimedRealAssignment>(reset), guard, invariant);
        })
        .def("has_mode", &DiscreteTimeHybridAutomaton::has_mode)
        .def("has_equation", &DiscreteTimeHybridAutomaton::has_equation)
        .def("has_inclusion", &DiscreteTimeHybridAutomaton::has_inclusion)
        .def("has_transition", &DiscreteTimeHybridAutomaton::has_transition)
        .def("target", &DiscreteTimeHybridAutomaton::target)
        .def("state_space", &DiscreteTimeHybridAutomaton::state_space)
        .def("transition_kind", &DiscreteTimeHybridAutomaton::transition_kind)
        .def("number_of_modes", [](const DiscreteTimeHybridAutomaton& automaton) { return automaton.locations().size(); });
}
