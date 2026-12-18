/**
 * @file app.c
 * @brief SDL3 application shell and starter demo implementation.
 *
 * Out of the box, this file implements a working starter demo:
 * - Resizable window with a VSync-enabled 2D renderer
 * - Optional 440 Hz stereo audio stream (--audio / SPACE to toggle)
 * - Optional webcam capture and letterboxed preview (--camera)
 * - A debug HUD showing active SDL drivers and controls
 *
 * ============================================================================
 * Quick-Start Guide: Turning This Template Into Something New
 * ============================================================================
 * 1. Rename the project folder (or set PROJECT and VERSION in config.mk),
 *    then update the reverse-DNS app identifier in SDL_SetAppMetadata()
 *    inside app_init().
 * 2. Customize your default window size, window flags, and enabled subsystems
 *    in app_default_config() below.
 * 3. Add your own assets and simulation/game fields to AppState in
 *    include/app.h. Split larger features into new src/<module>.c and
 *    include/<module>.h files; the Makefile compiles all src/ .c files
 *    automatically.
 * 4. Replace the starter demo logic in app_event(), app_iterate(), and
 *    app_render(), and delete any starter audio/camera helpers you do not use.
 * 5. Release every texture, font, sound, or buffer you allocate inside
 *    app_quit() in reverse initialization order.
 * ============================================================================
 */

#include "app.h"

#include <stddef.h>

/* Injected by the Makefile from config.mk; fallbacks keep other tools happy. */
#ifndef PROJECT_NAME
#define PROJECT_NAME "SDL3-Template"
#endif
#ifndef PROJECT_VERSION
#define PROJECT_VERSION "0.1.0"
#endif

/* --- Defaults and Starter Demo Constants --------------------------------- */

enum {
	/* Default window dimensions; override here or via AppConfig. */
	APP_DEFAULT_WIDTH = 1280,
	APP_DEFAULT_HEIGHT = 720,

	/* Standard 48 kHz stereo audio settings (reusable for real audio too). */
	APP_AUDIO_SAMPLE_RATE = 48000,
	APP_AUDIO_CHANNELS = 2,
	APP_AUDIO_CHUNK_FRAMES = 512,
};

/* Starter demo constants (safe to delete when replacing the tone/HUD). */
static const float APP_AUDIO_TONE_HZ = 440.0F;
static const float APP_AUDIO_TONE_AMPLITUDE = 0.12F;
static const float APP_HUD_SCALE = 2.0F;

/*
 * Returns the baseline startup configuration used by main.c and tests.
 *
 * Customize this for your project:
 * - Change .width / .height for your target resolution.
 * - Combine .window_flags (e.g., SDL_WINDOW_RESIZABLE |
 *   SDL_WINDOW_HIGH_PIXEL_DENSITY, or SDL_WINDOW_FULLSCREEN).
 * - Set .enable_audio = true if your app always plays sound (and leave
 *   .play_test_tone = false).
 */
AppConfig app_default_config(void) {
	const AppConfig cfg = {
		.title = PROJECT_NAME,
		.width = APP_DEFAULT_WIDTH,
		.height = APP_DEFAULT_HEIGHT,
		.window_flags = SDL_WINDOW_RESIZABLE,
		.enable_video = true,
		.enable_audio = false,
		.enable_camera = false,
		.play_test_tone = false,
	};
	return cfg;
}

/* --- Subsystem Initialization -------------------------------------------- */

/*
 * Creates the window and SDL3 2D renderer.
 *
 * Extending for a new project:
 * - For pixel-art or resolution-independent 2D games, call
 *   SDL_SetRenderLogicalPresentation() here (e.g., 320x180 or 1920x1080).
 * - Load startup textures or fonts right after renderer creation (or in
 *   app_init()) and store them in AppState.
 * - For 3D or custom shaders, replace SDL_CreateWindowAndRenderer() with
 *   SDL_CreateWindow() + SDL_CreateGPUDevice() (SDL3 GPU API).
 */
static bool app_init_video(AppState *state) {
	if(!SDL_CreateWindowAndRenderer(
		   state->config.title, state->config.width, state->config.height,
		   state->config.window_flags, &state->window, &state->renderer)) {
		SDL_LogError(SDL_LOG_CATEGORY_VIDEO,
					 "Couldn't create window and renderer: %s", SDL_GetError());
		return false;
	}
	/* Enable VSync (1) to cap frame rate to the display refresh rate. */
	(void)SDL_SetRenderVSync(state->renderer, 1);
	return true;
}

/*
 * Opens the default playback device through SDL3's SDL_AudioStream API.
 *
 * SDL3 opens audio devices paused by default, so SDL_ResumeAudioStreamDevice()
 * is required before audio plays. For real sound effects or music:
 * - Push decoded PCM data (e.g., from SDL_LoadWAV) with
 *   SDL_PutAudioStreamData(), or
 * - Register a pull callback via SDL_SetAudioStreamGetCallback() for custom
 *   mixing.
 */
static void app_init_audio(AppState *state) {
	const SDL_AudioSpec spec = {
		.format = SDL_AUDIO_F32,
		.channels = APP_AUDIO_CHANNELS,
		.freq = APP_AUDIO_SAMPLE_RATE,
	};

	state->audio_stream = SDL_OpenAudioDeviceStream(
		SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
	if(state->audio_stream == nullptr) {
		SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO,
					"Couldn't open default playback stream: %s",
					SDL_GetError());
		return;
	}
	(void)SDL_ResumeAudioStreamDevice(state->audio_stream);
}

/*
 * Starter helper: enumerates cameras and opens the first available device.
 * Permission is requested asynchronously by the OS (see
 * SDL_EVENT_CAMERA_DEVICE_APPROVED / DENIED in app_event()).
 * Delete this helper if your project does not need webcam input.
 */
static void app_init_camera(AppState *state) {
	int camera_count = 0;
	SDL_CameraID *cameras = SDL_GetCameras(&camera_count);

	if(cameras == nullptr) {
		SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Couldn't enumerate cameras: %s",
					SDL_GetError());
		return;
	}

	if(camera_count > 0) {
		state->camera = SDL_OpenCamera(cameras[0], nullptr);
		if(state->camera == nullptr) {
			SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Couldn't open camera: %s",
						SDL_GetError());
		}
	} else {
		SDL_LogInfo(SDL_LOG_CATEGORY_VIDEO,
					"Camera subsystem enabled, no camera devices detected.");
	}

	SDL_free(cameras);
}

/* --- Starter Demo Audio and Camera Helpers ------------------------------- */

/*
 * Starter demo: synthesizes a 440 Hz stereo sine wave while keeping ~100 ms
 * of audio buffered (non-blocking backpressure via SDL_GetAudioStreamQueued()).
 * Replace this with your own audio mixer/streaming or delete it if unused.
 */
static void app_pump_audio(AppState *state) {
	if(state->audio_stream == nullptr || !state->play_test_tone) {
		return;
	}

	const int target_bytes =
		(APP_AUDIO_SAMPLE_RATE / 10) * APP_AUDIO_CHANNELS * (int)sizeof(float);
	const int queued = SDL_GetAudioStreamQueued(state->audio_stream);

	if(queued < 0 || queued >= target_bytes) {
		return;
	}

	float samples[APP_AUDIO_CHUNK_FRAMES * APP_AUDIO_CHANNELS];
	const float two_pi = 2.0F * SDL_PI_F;
	const float phase_step =
		(two_pi * APP_AUDIO_TONE_HZ) / (float)APP_AUDIO_SAMPLE_RATE;

	for(size_t i = 0; i < (size_t)APP_AUDIO_CHUNK_FRAMES; ++i) {
		const float sample =
			SDL_sinf(state->audio_phase) * APP_AUDIO_TONE_AMPLITUDE;
		samples[i * 2] = sample;
		samples[(i * 2) + 1] = sample;
		state->audio_phase += phase_step;
		if(state->audio_phase >= two_pi) {
			state->audio_phase -= two_pi;
		}
	}

	(void)SDL_PutAudioStreamData(state->audio_stream, samples,
								 (int)sizeof(samples));
}

/*
 * Starter demo: polls for the latest camera frame, recreates the streaming
 * GPU texture if the camera dimensions/format change, uploads pixels, and
 * releases the frame. Every non-NULL SDL_AcquireCameraFrame() must be paired
 * with SDL_ReleaseCameraFrame(). Delete if your project does not use a camera.
 */
static void app_update_camera(AppState *state) {
	if(state->camera == nullptr || state->renderer == nullptr) {
		return;
	}

	Uint64 timestamp = 0;
	SDL_Surface *frame = SDL_AcquireCameraFrame(state->camera, &timestamp);
	if(frame == nullptr) {
		return;
	}

	if(state->camera_texture == nullptr ||
	   state->camera_texture->w != frame->w ||
	   state->camera_texture->h != frame->h ||
	   state->camera_texture->format != frame->format) {
		if(state->camera_texture != nullptr) {
			SDL_DestroyTexture(state->camera_texture);
			state->camera_texture = nullptr;
		}
		state->camera_texture =
			SDL_CreateTexture(state->renderer, frame->format,
							  SDL_TEXTUREACCESS_STREAMING, frame->w, frame->h);
	}

	if(state->camera_texture != nullptr) {
		(void)SDL_UpdateTexture(state->camera_texture, nullptr, frame->pixels,
								frame->pitch);
	}

	SDL_ReleaseCameraFrame(state->camera, frame);
}

/* Maps the OS camera permission state to a human-readable HUD label. */
static const char *app_camera_status(const AppState *state) {
	if(!state->config.enable_camera) {
		return "disabled";
	}
	if(state->camera == nullptr) {
		return "enabled (no device)";
	}
	switch(SDL_GetCameraPermissionState(state->camera)) {
	case SDL_CAMERA_PERMISSION_STATE_APPROVED:
		return "active";
	case SDL_CAMERA_PERMISSION_STATE_DENIED:
		return "denied";
	case SDL_CAMERA_PERMISSION_STATE_PENDING:
	default:
		return "awaiting permission";
	}
}

/*
 * Draws the camera texture centered and letterboxed inside the output.
 * This aspect-fit SDL_FRect pattern is handy to reuse when scaling any scene
 * render target or background image to fit a resizable window.
 */
static void app_render_camera(AppState *state) {
	if(state->camera_texture == nullptr) {
		return;
	}

	int out_w = 0;
	int out_h = 0;
	float tex_w = 0.0F;
	float tex_h = 0.0F;

	if(!SDL_GetRenderOutputSize(state->renderer, &out_w, &out_h) ||
	   !SDL_GetTextureSize(state->camera_texture, &tex_w, &tex_h) ||
	   out_w <= 0 || out_h <= 0 || tex_w <= 0.0F || tex_h <= 0.0F) {
		(void)SDL_RenderTexture(state->renderer, state->camera_texture, nullptr,
								nullptr);
		return;
	}

	const float scale_x = (float)out_w / tex_w;
	const float scale_y = (float)out_h / tex_h;
	const float fit_scale = (scale_x < scale_y) ? scale_x : scale_y;
	const float dst_w = tex_w * fit_scale;
	const float dst_h = tex_h * fit_scale;
	const SDL_FRect dst = {
		.x = ((float)out_w - dst_w) * 0.5F,
		.y = ((float)out_h - dst_h) * 0.5F,
		.w = dst_w,
		.h = dst_h,
	};

	(void)SDL_RenderTexture(state->renderer, state->camera_texture, nullptr,
							&dst);
}

/* --- Rendering ----------------------------------------------------------- */

/*
 * Main rendering hook called once per frame from app_iterate().
 *
 * Typical frame order for a new 2D app or game:
 * 1. Clear the backbuffer with SDL_SetRenderDrawColor() + SDL_RenderClear().
 * 2. Draw your world, sprites, shapes, and textures (SDL_RenderTexture(),
 *    SDL_RenderFillRect(), SDL_RenderGeometry(), etc.).
 * 3. Draw UI / HUD overlays (SDL_RenderDebugText* is built in for quick debug
 *    readouts; guard it with #ifdef DEBUG or replace it with your own UI).
 * 4. Present the completed frame with SDL_RenderPresent().
 */
static void app_render(AppState *state) {
	if(state->renderer == nullptr) {
		return;
	}

	/* 1. Clear the screen with a dark slate background. */
	(void)SDL_SetRenderDrawColor(state->renderer, 20, 24, 34, SDL_ALPHA_OPAQUE);
	(void)SDL_RenderClear(state->renderer);

	/* 2. Draw scene content (replace app_render_camera with your own draw). */
	app_render_camera(state);

	/* 3. Starter debug HUD overlay (replace or wrap in #ifdef DEBUG). */
	const int sdl_ver = SDL_GetVersion();
	const char *video_driver = SDL_GetCurrentVideoDriver();
	const char *renderer_name = SDL_GetRendererName(state->renderer);
	const char *audio_driver = SDL_GetCurrentAudioDriver();
	const char *audio_status = "disabled";
	if(state->config.enable_audio) {
		if(state->audio_stream == nullptr) {
			audio_status = "enabled (no device)";
		} else if(state->play_test_tone) {
			audio_status = "active (440 Hz tone ON)";
		} else {
			audio_status = "active (tone muted)";
		}
	}

	(void)SDL_SetRenderScale(state->renderer, APP_HUD_SCALE, APP_HUD_SCALE);
	(void)SDL_SetRenderDrawColor(state->renderer, 235, 242, 255,
								 SDL_ALPHA_OPAQUE);

	const float line_x = 12.0F;
	const float line_step = 14.0F;
	float line_y = 12.0F;

	(void)SDL_RenderDebugTextFormat(
		state->renderer, line_x, line_y, "%s %s (SDL %d.%d.%d)",
		state->config.title, PROJECT_VERSION, SDL_VERSIONNUM_MAJOR(sdl_ver),
		SDL_VERSIONNUM_MINOR(sdl_ver), SDL_VERSIONNUM_MICRO(sdl_ver));
	line_y += line_step;

	(void)SDL_RenderDebugTextFormat(
		state->renderer, line_x, line_y, "Video: %s (%s)",
		video_driver != nullptr ? video_driver : "none",
		renderer_name != nullptr ? renderer_name : "unknown");
	line_y += line_step;

	(void)SDL_RenderDebugTextFormat(
		state->renderer, line_x, line_y, "Audio: %s [%s]", audio_status,
		audio_driver != nullptr ? audio_driver : "none");
	line_y += line_step;

	(void)SDL_RenderDebugTextFormat(state->renderer, line_x, line_y,
									"Camera: %s", app_camera_status(state));
	line_y += line_step;

	if(state->audio_stream != nullptr) {
		(void)SDL_RenderDebugText(
			state->renderer, line_x, line_y,
			"Controls: ESC Quit | SPACE Toggle Test Tone");
	} else {
		(void)SDL_RenderDebugText(state->renderer, line_x, line_y,
								  "Controls: ESC Quit");
	}

	/* Always reset render scale before presenting or drawing unscaled elements.
	 */
	(void)SDL_SetRenderScale(state->renderer, 1.0F, 1.0F);

	/* 4. Swap buffers / present the frame to the window. */
	(void)SDL_RenderPresent(state->renderer);
}

/* --- Public Application Lifecycle ---------------------------------------- */

/*
 * Initializes SDL subsystems, allocates AppState, and sets up devices.
 *
 * When building something new:
 * - Replace "com.example.sdl3template" with your own reverse-DNS app ID.
 * - Add extra SDL_INIT_* flags if needed (e.g., SDL_INIT_GAMEPAD,
 *   SDL_INIT_HAPTIC, SDL_INIT_SENSOR).
 * - Initialize your own game/app subsystems and load assets right after
 *   app_init_video(); on failure, clean up via app_quit() or free resources
 *   and return SDL_APP_FAILURE.
 */
SDL_AppResult app_init(AppState **out_state, const AppConfig *config) {
	if(out_state == nullptr) {
		return SDL_APP_FAILURE;
	}
	*out_state = nullptr;

	/* Sanitize configuration values so callers can override fields selectively.
	 */
	AppConfig cfg = (config != nullptr) ? *config : app_default_config();
	if(cfg.width <= 0) {
		cfg.width = APP_DEFAULT_WIDTH;
	}
	if(cfg.height <= 0) {
		cfg.height = APP_DEFAULT_HEIGHT;
	}
	if(cfg.title == nullptr || cfg.title[0] == '\0') {
		cfg.title = PROJECT_NAME;
	}

	/* TODO: Change the third argument to your project's reverse-DNS ID. */
	(void)SDL_SetAppMetadata(cfg.title, PROJECT_VERSION,
							 "com.example.sdl3template");

	SDL_InitFlags flags = SDL_INIT_EVENTS;
	if(cfg.enable_video) {
		flags |= SDL_INIT_VIDEO;
	}
	if(cfg.enable_audio) {
		flags |= SDL_INIT_AUDIO;
	}
	if(cfg.enable_camera) {
		flags |= SDL_INIT_CAMERA;
	}

	if(!SDL_InitSubSystem(flags)) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
					 "SDL_InitSubSystem failed: %s", SDL_GetError());
		return SDL_APP_FAILURE;
	}

	/* Zero-initialize AppState so cleanup in app_quit() is always NULL-safe. */
	AppState *state = SDL_calloc(1, sizeof(*state));
	if(state == nullptr) {
		SDL_QuitSubSystem(flags);
		return SDL_APP_FAILURE;
	}

	state->config = cfg;
	state->init_flags = flags;
	state->play_test_tone = cfg.play_test_tone;
	state->start_ticks = SDL_GetTicks();

	if(cfg.enable_video && !app_init_video(state)) {
		SDL_QuitSubSystem(flags);
		SDL_free(state);
		return SDL_APP_FAILURE;
	}
	if(cfg.enable_audio) {
		app_init_audio(state);
	}
	if(cfg.enable_camera) {
		app_init_camera(state);
	}

	/* TODO: Initialize your scene/world and load textures/assets here. */

	*out_state = state;
	return SDL_APP_CONTINUE;
}

/*
 * Input and window/device event handling hook.
 *
 * Add cases to the switch for the events your application handles:
 * - Keyboard: SDL_EVENT_KEY_DOWN / SDL_EVENT_KEY_UP (check event->key.repeat
 *   to ignore auto-repeat, or use event->key.scancode / SDL_SCANCODE_* for
 *   physical WASD/arrow keys independent of keyboard layout).
 * - Mouse: SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_MOTION,
 *   SDL_EVENT_MOUSE_WHEEL.
 * - Window: SDL_EVENT_WINDOW_RESIZED, SDL_EVENT_WINDOW_FOCUS_LOST.
 * - Gamepad: SDL_EVENT_GAMEPAD_ADDED, SDL_EVENT_GAMEPAD_BUTTON_DOWN.
 */
SDL_AppResult app_event(AppState *state, const SDL_Event *event) {
	if(event == nullptr) {
		return SDL_APP_CONTINUE;
	}

	switch(event->type) {
	case SDL_EVENT_QUIT:
		return SDL_APP_SUCCESS;
	case SDL_EVENT_KEY_DOWN:
		if(event->key.key == SDLK_ESCAPE) {
			return SDL_APP_SUCCESS;
		}
		/* Starter demo control: SPACE toggles the 440 Hz tone; replace freely.
		 */
		if(event->key.key == SDLK_SPACE && state != nullptr &&
		   state->audio_stream != nullptr) {
			if(state->play_test_tone) {
				state->play_test_tone = false;
				(void)SDL_ClearAudioStream(state->audio_stream);
			} else {
				state->play_test_tone = true;
			}
		}
		break;
	case SDL_EVENT_CAMERA_DEVICE_APPROVED:
		SDL_LogInfo(SDL_LOG_CATEGORY_VIDEO, "Camera access approved.");
		break;
	case SDL_EVENT_CAMERA_DEVICE_DENIED:
		SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Camera access denied.");
		break;
	default:
		break;
	}

	return SDL_APP_CONTINUE;
}

/*
 * Per-frame update and render hook called continuously by SDL3.
 *
 * Typical loop for a new app or game:
 * 1. Compute frame delta time (`dt`) using SDL_GetTicksNS() and a `last_ticks`
 *    field on AppState (clamp `dt` so pausing/breakpoints do not cause jumps).
 * 2. Update simulation, physics, animations, and AI using `dt`.
 * 3. Call app_render(state) to draw the updated frame.
 * Remove app_pump_audio() / app_update_camera() if you do not use them.
 */
SDL_AppResult app_iterate(AppState *state) {
	if(state == nullptr) {
		return SDL_APP_FAILURE;
	}

	++state->frame_count;
	app_pump_audio(state);
	app_update_camera(state);
	app_render(state);

	return SDL_APP_CONTINUE;
}

/*
 * Reverse-order teardown called when the application exits.
 *
 * Destroy your own resources (textures, fonts, audio buffers, world state)
 * BEFORE destroying the renderer and window, then close devices, quit the
 * initialized SDL subsystems, free AppState, and call SDL_Quit().
 */
void app_quit(AppState *state, SDL_AppResult result) {
	(void)result;

	if(state == nullptr) {
		return;
	}

	/* TODO: Destroy any custom textures, fonts, or game state here first. */

	if(state->camera_texture != nullptr) {
		SDL_DestroyTexture(state->camera_texture);
		state->camera_texture = nullptr;
	}
	if(state->camera != nullptr) {
		SDL_CloseCamera(state->camera);
		state->camera = nullptr;
	}
	if(state->audio_stream != nullptr) {
		SDL_DestroyAudioStream(state->audio_stream);
		state->audio_stream = nullptr;
	}
	if(state->renderer != nullptr) {
		SDL_DestroyRenderer(state->renderer);
		state->renderer = nullptr;
	}
	if(state->window != nullptr) {
		SDL_DestroyWindow(state->window);
		state->window = nullptr;
	}
	if(state->init_flags != 0) {
		SDL_QuitSubSystem(state->init_flags);
		state->init_flags = 0;
	}

	SDL_free(state);
	SDL_Quit();
}
