/*
 * game.h
 * Defines numerous useful structs/enums related to the game or
 * game state.
 *
 *  Created on: Dec 8, 2026
 *      Author: lukew, shane
 */

#ifndef SRC_GAME_H_
#define SRC_GAME_H_

// headers
#include "main.h"
#include "seg7.h"
#include <stdbool.h>

// variable declarations
extern char Animate_On;
extern char Message_Length;
extern char *Save_Pointer;
extern char *Message_Pointer;
extern int Delay_msec;
extern int Delay_counter;

// Enumeration definitions \\
// Player information struct.
enum player_e {
    PLAYER_A, // <- 0
    PLAYER_B, // <- 1
    PLAYER_QUANTITY, // <- 2
};

// Segment brightness settings.
enum map_segment_e {
    STILL, // off = 0
    MISS, // dim = 1
    HIT, // bright = 2
    CURSOR, // blinking = 3
    CURSOR_OVERLAP, // blinking + dim = 4
	BOAT, // ship segment = 5
};

// Map type: SHIP maps, SHOT maps, and the number of maps (2).
enum map_type_e {
    SHIP,
    SHOT,
    MAP_TYPE_QUANTITY,
};

// Game states for our FSM. Start -> P1_PLACE -> P2_PLACE etc.
// Transition between each state change.
enum game_state_e {
    STATE_START,
    STATE_P1_PLACE,
    STATE_P2_PLACE,
    STATE_P1_TURN,
    STATE_P2_TURN,
    STATE_RESULT,
    STATE_TRANSITION,
};

// Enum defining each segment of the seg7 display so
// we don't have to use raw bit values.
enum seg7_segments_e {
    SEG7_TOP = (1 << 0),
    SEG7_TOP_RIGHT = (1 << 1),
    SEG7_BOTTOM_RIGHT = (1 << 2),
    SEG7_BOTTOM = (1 << 3),
    SEG7_BOTTOM_LEFT = (1 << 4),
    SEG7_TOP_LEFT = (1 << 5),
    SEG7_MIDDLE = (1 << 6),
    SEG7_DOT = (1 << 7),
};

// Structure definitions \\
// Map struct. Maps contain two 2D arrays, one for the horizontal component, and
// one for the vertical component.
typedef struct {
    unsigned char horizontal[3][8];
    unsigned char vertical[2][16];
} map;

// Player struct. Players have boats and ship/shot maps.
typedef struct {
    int boats;
    map maps[MAP_TYPE_QUANTITY];
    bool turnEnded;
} player;

// Button struct. Created for the purpose of debouncing pc10/pc11.
typedef struct {
	bool last_raw;		 // raw button input from IDR
	bool stable;		 // true for one tick when button debounces
	bool pressed;		 // true after debounce, debounced button val
	uint32_t last_press; // tick when raw initially changes
} button;

// State function prototype
typedef void (fn_state) ( void );

// Game logic prototype. Resembles a game tick, runs every frame and controls
// the FSM.
void game_logic( void );

// additional function prototypes \\
// Increment's device_state's time variable, which we use for segment dimming/blinking.
extern void timer_step ( void );

// Function that takes a map and bool (representing a double ship or not) and draws
// the blinking cursor on the 7 segment display. Returns a new map with the cursor drawn.
map draw_cursor (map, bool);

// Function that normalizes our pa1 and pa2 values into indices that we can use to
// index our maps.
void normalizePot();

// Function that, provided a string of ascii characters, displays a scrolling message
// on the 7 segment display.
void scroll_message(char *);

// Function to place ships provided a ship map pointer and a bool representing if we
// are placing a double ship or not. Returns a bool true when the ship was placed
// successfully, false otherwise.
bool place_ship(map *, bool);

// Function that takes a pointer to a specific tile in a map and directly handles boat
// placement logic.
void determine_cursor_state(char *tile);

// Function that takes a pointer to a tile in a shot map, and a tile in a ship map as well
// as a player number and returns true when shooting this shot is valid. False otherwise.
bool determine_shot_state(unsigned char *shotMapTile, char shipMapTile, int player);

// Function used to re-initialize our maps after one playthrough of the game to allow
// seamless transition back to STATE_START.
void createMaps();

#endif /* SRC_GAME_H_ */
