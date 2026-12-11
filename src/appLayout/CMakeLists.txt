add_library(appLayout STATIC appLayout.cpp)
target_link_libraries(appLayout
    PUBLIC navBar
    PUBLIC home
    PUBLIC bayes
    PUBLIC search
    PUBLIC coloring
    PUBLIC decisionTree
    PRIVATE imgui
)
