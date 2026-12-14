#pragma once
// lightsh - the LightOS interactive shell. Runs as PID 1 on the main task
// and never returns; foreground apps take over the console while they run.
void shell_run();
