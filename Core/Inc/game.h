/*
 * game.h
 * Defines numerous useful structs/enums related to the game or
 * game state.
 *
 *  Created on: Dec 8, 2026
 *      Author: law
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

// enumeration definitions
enum player_e {
    PLAYER_A, // <- 0
    PLAYER_B, // <- 1
    PLAYER_QUANTITY, // <- 2
};

// segment brightness
enum map_segment_e {
    STILL, // off = 0
    MISS, // dim = 1
    HIT, // bright = 2
    CURSOR, // blinking = 3
    CURSOR_OVERLAP, // blinking + dim = 4
	BOAT, // ship segment = 5
};

// ???
enum map_type_e {
    SHIP,
    SHOT,
    MAP_TYPE_QUANTITY,
};

enum game_state_e {
    STATE_START,
    STATE_P1_PLACE,
    STATE_P2_PLACE,
    STATE_P1_TURN,
    STATE_P2_TURN,
    STATE_RESULT,
    STATE_TRANSITION,
};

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

// structure definitions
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

typedef struct {
	bool last_raw;		 // raw button input from IDR
	bool stable;		 // true for one tick when button debounces
	bool pressed;		 // true after debounce, debounced button val
	uint32_t last_press; // tick when raw initially changes
} button;

typedef void (fn_state) ( void );

void game_logic( void ); // TEMPORARY, THIS IS BAD. avoid directly accessing game logic in main.c for encapsulation purposes

// function prototypes
extern void timer_step ( void );
map draw_cursor (map, bool);
void normalizePot();
void scroll_message(char *);
bool place_ship(map *, bool);
void determine_cursor_state(char *tile);
bool determine_shot_state(unsigned char *shotMapTile, char shipMapTile, int player);
void createMaps();

#endif /* SRC_GAME_H_ */
