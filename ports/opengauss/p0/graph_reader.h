#pragma once
// Only pass scalar data across the planner / Lite reader boundary.
struct GraphReader;
GraphReader* newGraphReader();
void startGraphReader(GraphReader*, const Datum args[5]);
bool nextGraphReader(GraphReader*, int64 result[4]);
void addGraphStats(const GraphReader*, int64 totals[10]);
