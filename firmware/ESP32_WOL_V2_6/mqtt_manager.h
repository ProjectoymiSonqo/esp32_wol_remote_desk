#pragma once
void beginCloud();
bool serviceCloud();
void serviceCommands(bool cloud, bool link);
bool reportDesktop(const char *state);
bool reportHeartbeat(char *payload);
