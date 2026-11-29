if(NOT TARGET hybrid)
    ariadne_add_submodule(hybrid)
endif()
if(NOT TARGET neural_set)
    ariadne_add_submodule(neural-set)
endif()


if(NOT TARGET expression_set)
    ariadne_add_submodule(expression-set)
endif()
