#pragma once
// Port of sites.js: the buildings that make each city that city.
#include "plot.hpp"

// What stands on the block with its middle there, or nothing.
std::string siteAt(double x, double z);
void buildSite(const std::string& site, const Plot& g, const T::Geometry& round, const Solid4& solid);
