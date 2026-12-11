add_library(decision_tree_core STATIC decisionTree.cpp weatherData.cpp)
target_link_libraries(decision_tree_core PRIVATE csv)

add_library(decisionTree STATIC decisionTreeView.cpp decisionTreeDiagram.cpp)
target_link_libraries(decisionTree PUBLIC decision_tree_core PRIVATE imgui raylib)
