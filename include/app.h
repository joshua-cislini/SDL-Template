/**
 * @file app.h
 * @brief Application lifecycle, subsystem configuration, and state management.
 *
 * This header is the public contract shared by src/main.c, src/app.c, and
 * tests/test_app.c. It provides a ready-to-use SDL3 application shell covering
 * video/screen, 2D rendering, audio playback streaming, and camera capture.
 *
 * How to build something new from this template:
 * - Add new modules as pairs of include/<module>.h + src/<module>.c (or keep
 *   internal-only headers inside src/). The Makefile discovers all .c files in
 *   src/ and subdirectories recursively—no build-file edits needed.
 * - Drop third-party dependencies into include/ (headers), lib/ (static or
 *   import libraries), and bin/ (runtime .dll/.so/.dylib files).
 * - Extend AppConfig and AppState below with your own settings, assets, and
 *   simulation state, and remove any starter audio/camera fields you do not
 *   need.
 */
#ifndef APP_H
#define APP_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Startup configuration for the SDL3 application shell.
 *
 * Add new startup options here for your project (for example fullscreen,
 * VSync, volume, or an asset directory path), set their defaults in
 * app_default_config(), and optionally override them from CLI flags in
 * src/main.c.
 */
typedef struct AppConfig {
	const char *title; /**< Window title (NULL uses PROJECT_NAME). */
	int width;		   /**< Initial window width in pixels. */
	int height;		   /**< Initial window height in pixels. */
	SDL_WindowFlags
		window_flags;  /**< Flags passed to SDL_CreateWindowAndRenderer. */
	bool enable_video; /**< Initialize video, window, and 2D renderer. */
	bool
		enable_audio; /**< Initialize audio and open default playback stream. */
	bool enable_camera;	 /**< Initialize camera and open first available device.
						  */
	bool play_test_tone; /**< Play a 440 Hz test tone when audio is active. */
} AppConfig;

/**
 * @brief Runtime state owned by the SDL3 application shell.
 *
 * Passed into every lifecycle function instead of using file-scope globals,
 * which makes the app easier to test in tests/test_app.c.
 *
 * When building something new, add your own runtime fields here—for example:
 * - `Uint64 last_ticks;` for frame delta-time calculation
 * - Loaded assets (`SDL_Texture *`, audio chunks, fonts)
 * - Input state, camera/viewport transforms, or your top-level scene/world
 *   struct
 *
 * You can delete the optional starter-demo fields (`audio_stream`, `camera`,
 * `camera_texture`, `audio_phase`, `play_test_tone`) if your project does not
 * use them.
 */
typedef struct AppState {
	/* --- Core shell state (keep for most SDL3 apps) --- */
	AppConfig config;		  /**< Active startup configuration copy. */
	SDL_InitFlags init_flags; /**< SDL subsystems initialized by app_init(). */
	SDL_Window *window;		/**< Main window (NULL when enable_video=false). */
	SDL_Renderer *renderer; /**< 2D renderer bound to @ref window. */
	Uint64 start_ticks;		/**< SDL_GetTicks() timestamp at startup (ms). */
	Uint64 frame_count;		/**< Total frames processed by app_iterate(). */

	/* --- Starter demo fields (customize or remove if unused) --- */
	SDL_AudioStream *audio_stream; /**< Playback stream (if enable_audio). */
	SDL_Camera *camera;			   /**< Capture device (if enable_camera). */
	SDL_Texture *camera_texture;   /**< Streaming texture for camera frames. */
	float audio_phase;			   /**< Oscillator phase for 440 Hz tone. */
	bool play_test_tone;		   /**< Runtime toggle for starter test tone. */
} AppState;

/**
 * @brief Returns default configuration (1280x720 resizable window, video on).
 *
 * Customize this function in src/app.c to change your project's default
 * window dimensions, flags, and enabled SDL subsystems.
 */
AppConfig app_default_config(void);

/**
 * @brief Initializes SDL subsystems, devices, and application state.
 *
 * Use this for one-time startup: initializing custom subsystems, creating
 * your initial scene/world, and loading textures, fonts, or audio assets.
 *
 * @param out_state Receives the newly allocated AppState on SDL_APP_CONTINUE.
 * @param config    Optional configuration; NULL uses app_default_config().
 * @return SDL_APP_CONTINUE on success, or SDL_APP_FAILURE on fatal error.
 */
SDL_AppResult app_init(AppState **out_state, const AppConfig *config);

/**
 * @brief Handles a single SDL event.
 *
 * Route keyboard, mouse, gamepad, window resize, and quit events here.
 *
 * @param state Active application state (may be NULL).
 * @param event Event delivered by SDL.
 * @return SDL_APP_CONTINUE to keep running, or SDL_APP_SUCCESS/FAILURE to exit.
 */
SDL_AppResult app_event(AppState *state, const SDL_Event *event);

/**
 * @brief Advances one frame: queues audio, acquires camera frames, and renders.
 *
 * Put your per-frame simulation/game update logic and rendering calls here.
 *
 * @param state Active application state.
 * @return SDL_APP_CONTINUE to keep running, or SDL_APP_FAILURE on error.
 */
SDL_AppResult app_iterate(AppState *state);

/**
 * @brief Releases all SDL resources and frees @p state.
 *
 * Free custom textures, buffers, and subsystems here in reverse initialization
 * order. Safe to call even if @p state is NULL or initialization failed
 * partway.
 *
 * @param state  Application state allocated by app_init().
 * @param result Final application result code.
 */
void app_quit(AppState *state, SDL_AppResult result);

#ifdef __cplusplus
}
#endif

#endif /* APP_H */
