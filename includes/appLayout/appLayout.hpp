#pragma once

#include <navBar.hpp>
#include <home.hpp>
#include <bayes.hpp>
#include <search.hpp>
#include <coloringView.hpp>
#include <decisionTreeView.hpp>

class AppLayout {
    public:
        AppLayout() = default;
        ~AppLayout() = default;

        void draw();
    private:
        NavBar navBar;
        Home home;
        Bayes bayes;
        Search search;
        coloring::ColoringView coloringView;
        decision_tree::DecisionTreeView decisionTreeView;
};
