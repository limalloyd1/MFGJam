#pragma once 
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>
#include "gl.h"
#include <glm/glm.hpp>
#include "Shader.h"



class Window {
	public:
		Window(int width, int height) {
			this->width = width;
			this->height = height;
		}

		bool getState() {
			return this->state;
		}

		void flipState() {
			this->state = !this->state;
		}

		int getWidth() {
			return this->width;
		} 

		int getHeight() {
			return this->height;
		}

		int run() {
			// SDL_Init(SDL_INIT_EVERYTHING);
			if (SDL_Init(SDL_INIT_VIDEO) != 0) {
				printf("An error occured when opening window\n");
				return -1;
			}

			SDL_Window *window = SDL_CreateWindow("Game Jam Window", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, this->getWidth(), this->getHeight(), 0);
			SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, 0);
			SDL_Event event;
			while (this->getState()) {
				while (SDL_PollEvent(&event)) {
					if (event.type == SDL_QUIT) {
						this->flipState();
					}	

					if (event.type == SDL_KEYDOWN) {
						if (event.key.keysym.sym == SDLK_ESCAPE) {
							this->flipState();
						}
					}
				}

				SDL_SetRenderDrawColor(renderer, 0, 15, 25, 255);
				SDL_RenderClear(renderer);
				SDL_RenderPresent(renderer);

				SDL_Delay(16);
			}

			SDL_DestroyWindow(window);
			SDL_Quit();

			return 0;
		}
	private:
		int width;
		int height;
		bool state = true;
};

