//================================================================================================
/// @file main.cpp
///
/// @brief Implements main for the DDOP generator application
/// @author Adrian Del Grosso
///
/// @copyright 2023 Adrian Del Grosso and the Open-Agriculture developers
//================================================================================================
#include "gui.hpp"

#include <SDL3/SDL_main.h> // Gives main UTF-8 arguments on Windows

// Hide console window on windows, todo: maybe there's a nicer way to do this
// from CMake that is cross-platform friendly
#ifdef WIN32
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#endif // WIN32

int main(int aArgCount, char *apArgValues[])
{
#ifdef __EMSCRIPTEN__
	// In a browser, start() hands the loop to the page and main's stack frame goes away, so the GUI must outlive it
	static DDOPGeneratorGUI GUI;
#else
	DDOPGeneratorGUI GUI;
#endif

	GUI.start((2 <= aArgCount) ? apArgValues[1] : "");

	return 0;
}
