include(CTest)
set(UNIT_TESTS
    test_discrete_event
    test_difference_algebraic_equation
    test_discrete_time_hybrid_automaton
    test_difference_algebraic_inclusion
    test_odae
    test_hybrid_automaton
    test_hybrid_mode_structure
    test_hybrid_automaton_api
    test_hybrid_automaton_composite
    test_hybrid_provider_integration
    test_odai
    test_first_order_pde
    test_first_order_pde_model
    test_first_order_pde_model_header
    test_system_header
    test_neural_system
)
foreach(TEST IN LISTS UNIT_TESTS)
    add_executable(${TEST} ${TEST}.cpp)
    target_link_libraries(${TEST} PRIVATE ariadne-system system ariadne-testing)
    add_test(NAME ${TEST} COMMAND $<TARGET_FILE:${TEST}> --concise --logtonull)
    set_property(TEST ${TEST} PROPERTY LABELS "system")
endforeach()
add_custom_target(tests)
add_dependencies(tests ${UNIT_TESTS})
