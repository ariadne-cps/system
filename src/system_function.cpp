/***************************************************************************
 *            src/system_function.cpp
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

/** @file src/system_function.cpp
 *  @brief Implement symbolic system function builders.
 */

#include "system/system_function.hpp"

#include "function/functional.hpp"
#include "symbolic/expression.hpp"
#include "system/continuous_time_hybrid_automaton_interface.hpp"
#include "utility/container.hpp"

namespace Ariadne {

List<RealAssignment>
    algebraic_sort(const List<RealAssignment>& auxiliary) {
    List<RealVariable> lhs_array = left_hand_sides(auxiliary);
    LinkedList<RealVariable> lhs_list(lhs_array.begin(), lhs_array.end());
    Map<Identifier, Set<UntypedVariable> > dependencies;
    Set<UntypedVariable> variables(lhs_array.begin(), lhs_array.end());

    for (List<RealAssignment>::ConstIterator asgn_iter = auxiliary.begin();
         asgn_iter != auxiliary.end(); ++asgn_iter) {
        dependencies.insert(asgn_iter->lhs.base().name(), intersection(asgn_iter->rhs.arguments(), variables));
    }

    Map<Identifier, SizeType> assignment_table;
    for (SizeType i = 0; i != auxiliary.size(); ++i) {
        assignment_table.insert(auxiliary[i].lhs.base().name(), i);
    }

    List<RealAssignment> sorted_auxiliary;
    sorted_auxiliary.reserve(auxiliary.size());
    if (!lhs_list.empty()) {
        for (LinkedList<RealVariable>::Iterator iter = lhs_list.begin(); iter != lhs_list.end();) {
            if (dependencies[iter->name()].empty()) {
                for (Map<Identifier, Set<UntypedVariable> >::Iterator dep_iter = dependencies.begin(); dep_iter != dependencies.end(); ++dep_iter) {
                    dep_iter->second.remove(static_cast<UntypedVariable>(*iter));
                }
                sorted_auxiliary.append(auxiliary[assignment_table[iter->name()]]);
                dependencies.erase(iter->name());
                lhs_list.erase(iter);
                iter = lhs_list.begin();
            } else {
                ++iter;
            }
        }
        if (!lhs_list.empty())
            ARIADNE_THROW(AlgebraicLoopError, "ContinuousTimeHybridAutomaton::sort(List<RealAssignment>)",
                          "Algebraic dependencies among variables " << lhs_list << " in auxiliary equations " << auxiliary);
    }
    return sorted_auxiliary;
}

namespace {

// Symbolic substitution applies a list from first to last. A dependent
// assignment must therefore be substituted before its prerequisites.
// Reversing the topological order also resolves nested Function arguments.
List<RealAssignment> substitution_order(const List<RealAssignment>& algebraic) {
    const auto sorted = algebraic_sort(algebraic);
    List<RealAssignment> reversed;
    reversed.reserve(sorted.size());
    for (SizeType i = sorted.size(); i != 0u; --i) {
        reversed.append(sorted[i - 1u]);
    }
    return reversed;
}

} // namespace

EffectiveVectorMultivariateFunction make_auxiliary_function(
    const Space<Real>& state_space,
    const List<RealAssignment>& algebraic) {
    const auto ordered = substitution_order(algebraic);
    RealExpression default_expression;
    Vector<RealExpression> results(algebraic.size(), default_expression);
    // Keep the externally declared auxiliary output order.
    for (SizeType i = 0; i != algebraic.size(); ++i) {
        results[i] = substitute(algebraic[i].rhs, ordered);
    }
    return make_function(state_space, results);
}

EffectiveVectorMultivariateFunction make_dynamic_function(
    const Space<Real>& space,
    const List<RealAssignment>& algebraic,
    const List<DottedRealAssignment>& differential) {
    RealExpression default_expression;
    const auto ordered = substitution_order(algebraic);
    Vector<RealExpression> results(differential.size(), default_expression);
    for (SizeType i = 0; i != differential.size(); ++i) {
        results[space.index(differential[i].lhs.base())] = substitute(differential[i].rhs, ordered);
    }

    return make_function(space, results);
}

EffectiveVectorMultivariateFunction make_reset_function(
    const Space<Real>& space,
    const List<RealAssignment>& algebraic,
    const List<PrimedRealAssignment>& primed) {
    RealExpression default_expression;
    const auto ordered = substitution_order(algebraic);
    Vector<RealExpression> results(primed.size(), default_expression);
    for (SizeType i = 0; i != primed.size(); ++i) {
        results[i] = substitute(primed[i].rhs, ordered);
    }

    return make_function(space, results);
}

EffectiveScalarMultivariateFunction make_constraint_function(
    const Space<Real>& space,
    const List<RealAssignment>& algebraic,
    const ContinuousPredicate& constraint,
    Sign sign) {
    RealExpression constraint_expression = indicator(constraint, sign);
    return make_function(space, substitute(constraint_expression, substitution_order(algebraic)));
}

} // namespace Ariadne
