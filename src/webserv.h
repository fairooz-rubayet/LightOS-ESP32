#pragma once
#include <Arduino.h>

// Tiny HTTP server app: browse/download files and see sysinfo from any
// browser on the LAN. Start it with `web start` in the shell.
bool webserv_start();
void webserv_stop();
bool webserv_running();
