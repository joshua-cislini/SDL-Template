/**
 * @file test_app.c
 * @brief Headless starter tests for the SDL3 application shell.
 *
 * How testing works in this template:
 * - Every file named tests/test_<name>.c is auto-discovered by the Makefile
 *   and built into its own executable (build/<mode>/bin/test_<name>).
 * - src/main.c (MAIN_SRC) is excluded when linking tests so each test suite
 *   can define its own main().
 * - Any .c file in tests/ that does NOT start with "test_" (for example,
 *   tests/fixtures.c or tests/mock_input.c) is compiled as shared test support
 *   and linked into every test executable.
 * - Run all suites with `make test`, or a single suite with
 *   `make run-test_<name>` (e.g. `make run-test_app`).
 */

#include <SDL3/SDL.h>
#include <stddef.h>
#include <string.h>

#include "app.h"
#include "test_framework.h"

/*
 * Force SDL3's built-in "dummy" backends so tests run headlessly in CI and
 * terminals without a display server, audio hardware, or webcam.
 * Call this before app_init() whenever a test initializes SDL subsystems.
 */
static void enable_headless_drivers(void) {
	(void)SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	(void)SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
	(void)SDL_SetHint(SDL_HINT_CAMERA_DRIVER, "dummy");
}

/* Verifies the bundled SDL3 version and that dummy drivers are available. */
static void test_sdl_version_and_drivers(void) {
	const int ver = SDL_GetVersion();

	CHECK(ver >= SDL_VERSIONNUM(3, 4, 0));
	CHECK(SDL_GetNumVideoDrivers() > 0);
	CHECK(SDL_GetNumAudioDrivers() > 0);
	CHECK(SDL_GetNumCameraDrivers() > 0);
}

/* Update this test if you change defaults in app_default_config(). */
static void test_default_config(void) {
	const AppConfig cfg = app_default_config();

	CHECK(cfg.width > 0);
	CHECK(cfg.height > 0);
	CHECK(cfg.enable_video);
	CHECK(!cfg.enable_audio);
	CHECK(!cfg.enable_camera);
	CHECK(!cfg.play_test_tone);
}

/* Verifies window/renderer startup, one frame iteration, and clean teardown. */
static void test_screen_lifecycle(void) {
	enable_headless_drivers();

	AppConfig cfg = app_default_config();
	AppState *state = nullptr;

	CHECK_EQ_INT(SDL_APP_CONTINUE, app_init(&state, &cfg));
	CHECK(state != nullptr);
	if(state != nullptr) {
		CHECK(state->window != nullptr);
		CHECK(state->renderer != nullptr);
		CHECK((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) != 0);
		CHECK_EQ_INT(SDL_APP_CONTINUE, app_iterate(state));
		CHECK_EQ_INT(1, (long long)state->frame_count);
		app_quit(state, SDL_APP_SUCCESS);
	}
}

/* Starter audio test: update or remove if you drop audio_stream from AppState.
 */
static void test_audio_lifecycle(void) {
	enable_headless_drivers();

	AppConfig cfg = app_default_config();
	cfg.enable_video = false;
	cfg.enable_audio = true;
	cfg.play_test_tone = true;

	AppState *state = nullptr;
	CHECK_EQ_INT(SDL_APP_CONTINUE, app_init(&state, &cfg));
	CHECK(state != nullptr);
	if(state != nullptr) {
		CHECK(state->window == nullptr);
		CHECK(state->renderer == nullptr);
		CHECK(state->audio_stream != nullptr);
		CHECK((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) != 0);
		CHECK_EQ_INT(SDL_APP_CONTINUE, app_iterate(state));
		if(state->audio_stream != nullptr) {
			CHECK(SDL_GetAudioStreamQueued(state->audio_stream) > 0);
		}
		app_quit(state, SDL_APP_SUCCESS);
	}
}

/* Starter camera test: update or remove if you drop camera from AppState. */
static void test_camera_lifecycle(void) {
	enable_headless_drivers();

	AppConfig cfg = app_default_config();
	cfg.enable_video = true;
	cfg.enable_camera = true;

	AppState *state = nullptr;
	CHECK_EQ_INT(SDL_APP_CONTINUE, app_init(&state, &cfg));
	CHECK(state != nullptr);
	if(state != nullptr) {
		int count = 0;
		SDL_CameraID *cameras = SDL_GetCameras(&count);

		CHECK((SDL_WasInit(SDL_INIT_CAMERA) & SDL_INIT_CAMERA) != 0);
		CHECK_EQ_STR("dummy", SDL_GetCurrentCameraDriver());
		CHECK(cameras != nullptr);
		if(count > 0) {
			CHECK(state->camera != nullptr);
		} else {
			CHECK(state->camera == nullptr);
		}
		SDL_free(cameras);
		CHECK_EQ_INT(SDL_APP_CONTINUE, app_iterate(state));
		app_quit(state, SDL_APP_SUCCESS);
	}
}

/*
 * Demonstrates testing app_event() directly with synthetic SDL_Event structs.
 * Add similar tests for your own keybindings, mouse actions, or game states.
 */
static void test_events_quit_and_escape(void) {
	AppState state;
	SDL_zero(state);

	SDL_Event ev;
	SDL_zero(ev);
	ev.type = SDL_EVENT_QUIT;
	CHECK_EQ_INT(SDL_APP_SUCCESS, app_event(&state, &ev));

	SDL_zero(ev);
	ev.type = SDL_EVENT_KEY_DOWN;
	ev.key.key = SDLK_ESCAPE;
	CHECK_EQ_INT(SDL_APP_SUCCESS, app_event(&state, &ev));

	SDL_zero(ev);
	ev.type = SDL_EVENT_KEY_DOWN;
	ev.key.key = SDLK_A;
	CHECK_EQ_INT(SDL_APP_CONTINUE, app_event(&state, &ev));
}

/* Register each test function here; TEST_REPORT() returns non-zero on failure.
 */
int main(void) {
	RUN_TEST(test_sdl_version_and_drivers);
	RUN_TEST(test_default_config);
	RUN_TEST(test_screen_lifecycle);
	RUN_TEST(test_audio_lifecycle);
	RUN_TEST(test_camera_lifecycle);
	RUN_TEST(test_events_quit_and_escape);
	return TEST_REPORT();
}
