#pragma once
// The part of travel.js that knows where the airport terminal is.
extern double entrance, aisle, desk, gateAt;
void startTerminal();
bool terminalFloor(double x, double z);
