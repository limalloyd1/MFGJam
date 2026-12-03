#include <stdio.h>
#include <iostream>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL2_gfxPrimitives.h>
#include "Model.h"
#include "window.h"
#include "Shader.h"





int main(void) {
	int w = 800;
	int h = 800;
	std::cout << "[*] Window Initialized\n";
	Window win(w, h);
	int game = win.run();	
	return 0;
}
