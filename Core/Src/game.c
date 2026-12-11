/*
 * game.c
 *
 *  Created on: Dec 8, 2026
 *      Author: law
 */

/** !
 * Battleship implementation
 *
 * @file game.c
 *
 * @author law
 */

// headers
#include "game.h"
#include "main.h"
#include <math.h>

// constant definitions
#define DEBOUNCE_VALUE 30
#define MAX_MESSAGE_CHARS 80

// forward declarations
static void poll_switches ( void );
static void poll_potentiometers ( void );
static void store_message ( const char *p_message );

// buttons
static button btn10, btn11; // pc10/pc11 buttons

// message related variables
extern char Animate_On = 0;
char Message_Length = 0;
char *Message_Pointer;
char *Save_Pointer;
int Delay_msec = 0;
int Delay_counter = 0;
static char scroll_buffer[MAX_MESSAGE_CHARS + 20];

// state functions
static fn_state state_start;
static fn_state state_p1_place;
static fn_state state_p2_place;
static fn_state state_p1_turn;
static fn_state state_p2_turn;
static fn_state state_result;
static fn_state state_transition;

// current state stored inside game_logic, next state needed outside
static int state = STATE_START;
static int next_state = STATE_P1_PLACE;
static bool turnEnded = false;
static bool gameWon = false;

// map game states to respective functions
static fn_state *const _pfn_states[] = {
    [STATE_START] = state_start,
    [STATE_P1_PLACE] = state_p1_place,
    [STATE_P2_PLACE] = state_p2_place,
    [STATE_P1_TURN] = state_p1_turn,
    [STATE_P2_TURN] = state_p2_turn,
    [STATE_RESULT] = state_result,
    [STATE_TRANSITION] = state_transition,
};

struct {
    unsigned short sw; // the switches (16 switches -> 16 bits -> short)
    unsigned short ld; // the led's (16 leds -> 16 bits -> short)
    bool pc10; // true IF PC10 is down ELSE false
    bool pc11; // true IF PC11 is down ELSE false
    unsigned short _pa[3]; // raw potentiometer values (3 potentiometers -> 3 values -> array of 3 shorts)
    unsigned int time; // the time (in ms) since the board started (incremented by timer interrupt)
    unsigned int normalizedX;
    unsigned int normalizedY;
} device_state = {
    .sw = 0,
    .ld = 0,
    .pc10 = false,
    .pc11 = false,
    ._pa = {
        0, // <- PA1
        0, // <- PA2
        0, // <- PA3
    },
    .normalizedX = 0,
    .normalizedY = 0,
};

// player data
player players[PLAYER_QUANTITY] = {
    [PLAYER_A] = {
    	.boats = 0,
        .maps = {
            [SHIP] = { .horizontal = { 0 }, .vertical = { 0 }, }, // horizontal[3][8], vertical[2][16]
            [SHOT] = { .horizontal = { 0 }, .vertical = { 0 }, }
        },
    },
    [PLAYER_B] = {
		.boats = 0,
        .maps = {
            [SHIP] = { .horizontal = { 0 }, .vertical = { 0 }, },
            [SHOT] = { .horizontal = { 0 }, .vertical = { 0 }, }
        },
    },
};

void createMaps() {
	players[PLAYER_A].boats = 0;
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 8; j++) {
			players[PLAYER_A].maps[SHIP].horizontal[i][j] = 0;
		}
	}
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 16; j++) {
			players[PLAYER_A].maps[SHIP].vertical[i][j] = 0;
		}
	}
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 8; j++) {
			players[PLAYER_A].maps[SHOT].horizontal[i][j] = 0;
		}
	}
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 16; j++) {
			players[PLAYER_A].maps[SHOT].vertical[i][j] = 0;
		}
	}

	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 8; j++) {
			players[PLAYER_B].maps[SHIP].horizontal[i][j] = 0;
		}
	}
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 16; j++) {
			players[PLAYER_B].maps[SHIP].vertical[i][j] = 0;
		}
	}
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 8; j++) {
			players[PLAYER_B].maps[SHOT].horizontal[i][j] = 0;
		}
	}
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 16; j++) {
			players[PLAYER_B].maps[SHOT].vertical[i][j] = 0;
		}
	}

}

// button debounce function, takes a button, raw value from the IDR, and
// a timestamp from HAL_GetTick to debounce for DEBOUCE_VALUE time.
static void debounce_button(button *b, bool raw, uint32_t now) {
	b->pressed = false;
	if (raw != b->last_raw) { // update current button values
		b->last_raw = raw;
		b->last_press = now;
	} else if (raw != b->stable && (now - b->last_press) > DEBOUNCE_VALUE) { // button debounced
		b->stable = raw;
		if (raw) b->pressed = true;
	}
}

extern void input_poll (void) {
    // poll the switches
    poll_switches();
    // poll the potentiometers
    poll_potentiometers();
    // done
    return;
}

// Polls the switches and buttons pc10/pc11 as well, since
// they are on the same GPIO port.
static void poll_switches (void) {
    // todo: store the state of the switches in device_state.sw
    device_state.sw = 0;

    // poll buttons by taking first two bits of GPIOC->IDR shifted 10 right
    unsigned int inputData = GPIOC->IDR;
    inputData >>= 10;
    inputData &= 0b11; // we only care about the first two bits

    uint32_t now = HAL_GetTick(); // current time, used to find deltaTime in debounce
    debounce_button(&btn10, !(inputData & 0b1), now);
    debounce_button(&btn11, !((inputData >> 1) & 0b1), now);

    device_state.pc10 = btn10.pressed;
    device_state.pc11 = btn11.pressed;
    // done
    return;
}

static void poll_potentiometers (void) {

    ADC1->SQR3 = 1; // select ADC channel 0, change to ADC channel 1 for potentiometer
    ADC1->SR &= ~(1 << 1); // clear any stale EOC flag
    ADC1->CR2 |= 0b1 << 30; // *Start a conversion on ADC1 by forcing bit 30 in CR2 to 1 while keeping other bits unchanged*

    // Wait for conversion to complete (EOC = bit 1), with a timeout so we can't hang
    unsigned int timeout = 100000;
    while (!(ADC1->SR & (1 << 1)) && --timeout) { }

    if (ADC1->SR & 1<<1) // check for conversion completed
    {
    	// Update PA1 value in device_state
        device_state._pa[0] = ADC1->DR;// & 0x0FF0;
    }

    ADC1->SQR3 = 2; // select ADC channel 0, change to ADC channel 1 for potentiometer
    ADC1->SR &= ~(1 << 1); // clear any stale EOC flag
    ADC1->CR2 |= 0b1 << 30; // *Start a conversion on ADC1 by forcing bit 30 in CR2 to 1 while keeping other bits unchanged*

    timeout = 100000;
    while (!(ADC1->SR & (1 << 1)) && --timeout) { }

    if (ADC1->SR & 1<<1) // check for conversion completed
    {
        // Update PA2 value in device_state
        device_state._pa[1] = ADC1->DR;
    }
    normalizePot();
    return;
}

extern void timer_step (void) {
    // increment the time
    device_state.time++;
    // done
    return;
}

extern void draw_board (map _map) {
    // initialized data
    unsigned char _board[8] = { 0 };
    bool should_dim = (device_state.time % 25 == 0 );
    bool should_blink = ( (device_state.time / 250) % 2 == 0 );
    // todo draw ship segments as solid segments when map is a SHIP map.
    // draw the horizontal segments
    for (size_t i = 0; i < 8; i++) {
        // set the top segment based on the horizontal[0] map
        switch(_map.horizontal[0][i]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_TOP;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_TOP : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_TOP : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_TOP : 0) : 0; // correct?
                break;
        }
        switch(_map.horizontal[1][i]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_MIDDLE;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_MIDDLE : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_MIDDLE : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_MIDDLE : 0) : 0; // correct?
                break;
        }
        switch(_map.horizontal[2][i]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_BOTTOM;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_BOTTOM : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_BOTTOM : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_BOTTOM : 0) : 0; // correct?
                break;
        }
    }
    // draw the vertical segments
    for (size_t i = 0; i < 8; i++) {
        switch(_map.vertical[0][2 * i]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_TOP_LEFT;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_TOP_LEFT : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_TOP_LEFT : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_TOP_LEFT : 0) : 0; // correct?
                break;
        }
        switch(_map.vertical[0][2 * i + 1]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_TOP_RIGHT;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_TOP_RIGHT : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_TOP_RIGHT : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_TOP_RIGHT : 0) : 0; // correct?
                break;
        }
        switch(_map.vertical[1][2 * i]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_BOTTOM_LEFT;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_BOTTOM_LEFT : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_BOTTOM_LEFT : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_BOTTOM_LEFT : 0) : 0; // correct?
                break;
        }
        switch(_map.vertical[1][2 * i + 1]) {
            case STILL:
                _board[i] |= 0;
                break;
            case HIT:
            case BOAT:
                _board[i] |= SEG7_BOTTOM_RIGHT;
                break;
            case MISS:
                _board[i] |= should_dim ? SEG7_BOTTOM_RIGHT : 0;
                break;
            case CURSOR:
                _board[i] |= should_blink ? SEG7_BOTTOM_RIGHT : 0;
                break;
            case CURSOR_OVERLAP:
                _board[i] |= should_blink ? (should_dim ? SEG7_BOTTOM_RIGHT : 0) : 0; // correct?
                break;
        }
    }
    // write the board array to the seven segment display
    for(int i = 0; i < 8; i++)
    GPIOE->ODR = (0XFF00 | ~_board[i]) & ~(1<<((7-i)+8)),
    GPIOE->ODR |= 0xFF00;
    // done
    return;
}

/**
 * Noramlizes the analog value of PA1 and PA2 into integer values
 * representing indices for maps.
 */
void normalizePot () {
    device_state.normalizedX = lround((15.0 * device_state._pa[0] / 4095.0));
    device_state.normalizedY = lround((4.0 * device_state._pa[1] / 4095.0));
    device_state.normalizedY = 4 - device_state.normalizedY;
}

// Handles game FSM logic. Runs in the main loop within main.c, essentially
// the game tick.
void game_logic (void) {
    // poll every game frame
    input_poll();
    // update
    _pfn_states[state]();
    // state transition
    switch (state) {
        case STATE_TRANSITION:
            if (device_state.pc10) {
                Animate_On = 0;
                state = next_state;
                next_state = STATE_TRANSITION;
            }
            break;
        case STATE_START:
            if (device_state.pc10) {
            	Animate_On = 1;
                state = STATE_TRANSITION;
                next_state = STATE_P1_PLACE;
                scroll_message("P1 PLACE SHIPS");
            }
            break;
        // player 1 places boats
        case STATE_P1_PLACE:
            // transition
            if (players[PLAYER_A].boats >= 7) { // max boats placed
            	Animate_On = 1;
                state = STATE_TRANSITION;
                next_state = STATE_P2_PLACE;
                scroll_message("P2 PLACE SHIPS");
            }
            break;
        // player 2 places boats
        case STATE_P2_PLACE:
            // transition
            if (players[PLAYER_B].boats >= 7) {
            	Animate_On = 1;
                state = STATE_TRANSITION;
                next_state = STATE_P1_TURN;
                scroll_message("P1 SHOOTS");
            }
            break;
        // player 1 takes a shot
        case STATE_P1_TURN:
            // transition
            if ( turnEnded && !gameWon ) { // idk yet
            	Animate_On = 1;
                state = STATE_TRANSITION;
                next_state = STATE_P2_TURN;
                scroll_message("P2 SHOOTS");
                turnEnded = false;
            }
            else if ( turnEnded ) {
                state = STATE_RESULT;
                scroll_message("P1 WINS");
                // we don't need a transition state before the end of the game
                next_state = STATE_TRANSITION;
            }
            break;
        // player 2 takes a shot
        case STATE_P2_TURN:
            // transition
            if ( turnEnded && !gameWon ) { // idk yet
            	Animate_On = 1;
                state = STATE_TRANSITION;
                next_state = STATE_P1_TURN;
                scroll_message("P1 SHOOTS");
                turnEnded = false;
            }
            else if (turnEnded ) {
                state = STATE_RESULT;
                scroll_message("P2 WINS");
                // we don't need a transition state before the end of the game
                next_state = STATE_TRANSITION;
            }
            break;
        // game over
        case STATE_RESULT:
            if ( device_state.pc10 ) {
				createMaps();
				scroll_message("BATTLE SHIP");
				gameWon = false;
				turnEnded = false;
                state = STATE_START;
                next_state = STATE_TRANSITION;
            }
            break;
        // unknown state -> reset
        default:
            state = STATE_START;
            next_state = STATE_TRANSITION;
            break;
    }
    // done
    return;
}

// need
int max(int n1, int n2) {
    return n1 > n2 ? n1 : n2;
}

// might need later
int min(int n1, int n2) {
    return n1 < n2 ? n1 : n2;
}

// might need later
int clip(int n, int lower, int upper) {
    return max(lower, min(n, upper));
}

/**
 * Draws the cursor.
 */
map draw_cursor (map currentMap, bool isDoubleSize) {
    int Y = device_state.normalizedY;
    int X = device_state.normalizedX;
    int horiOrVert = Y % 2 == 0 && Y < 5 && X < 16 ? 1 : 0; // 1 = horizontal, 0 = vertical
    if (isDoubleSize) {
        Y = horiOrVert ? Y : 1;
        X = horiOrVert ? min(X, 13) : X;
    }

    if (horiOrVert) {
        determine_cursor_state(&currentMap.horizontal[Y / 2][X / 2]);
        if (isDoubleSize) { determine_cursor_state(&currentMap.horizontal[Y / 2][(X + 2) / 2]); } // correct?
    } else if (Y < 5 && X < 16) {
        determine_cursor_state(&currentMap.vertical[Y / 2][X]);
        if (isDoubleSize) { determine_cursor_state(&currentMap.vertical[1][X]); }  // correct.
    }
    return currentMap;
}

// helper method to clean up draw_cursor
void determine_cursor_state(char *tile) {
    *tile = *tile == STILL ? CURSOR : CURSOR_OVERLAP;
}

bool place_ship(map *shipMap, bool isDoubleSize) {
    int Y = device_state.normalizedY;
    int X = device_state.normalizedX;
    int horiOrVert = Y % 2 == 0 && Y < 5 && X < 16 ? 1 : 0; // 1 = horizontal, 0 = vertical
    if (isDoubleSize) {
        Y = horiOrVert ? Y : 1;
        X = horiOrVert ? min(X, 13) : X;
    }
    bool isShip = false;

    if (horiOrVert) {
        isShip |= shipMap->horizontal[Y / 2][X / 2] == BOAT;
        if (!isDoubleSize) {
            shipMap->horizontal[Y / 2][X / 2] = BOAT;
        } else {
            isShip |= shipMap->horizontal[Y / 2][(X + 2) / 2] == BOAT;
            if (!isShip) {
                shipMap->horizontal[Y / 2][X / 2] = BOAT;
                shipMap->horizontal[Y / 2][(X + 2) / 2] = BOAT;
            }
        }
    }
    else if (Y < 5 && X < 16) {
        isShip |= shipMap->vertical[Y / 2][X] == BOAT;
        if (!isDoubleSize) {
            shipMap->vertical[Y / 2][X] = BOAT;
        } else {
            isShip |= shipMap->vertical[1][X] == BOAT;
            if (!isShip) {
                shipMap->vertical[0][X] = BOAT;
                shipMap->vertical[1][X] = BOAT;
            }
        }  // correct...?
    }
    return !isShip;
}


bool shoot(map *shotMap, map shipMap, int player) {
    int Y = device_state.normalizedY;
    int X = device_state.normalizedX;
    int horiOrVert = Y % 2 == 0 && Y < 5 && X < 16 ? 1 : 0; // 1 = horizontal, 0 = vertical
    bool retVal = false;

    if (horiOrVert) {
        retVal = determine_shot_state(&shotMap->horizontal[Y / 2][X / 2], shipMap.horizontal[Y / 2][X / 2], player);
    } else if (Y < 5 && X < 16) {
        retVal = determine_shot_state(&shotMap->vertical[Y / 2][X], shipMap.vertical[Y / 2][X], player);
    }
    if (retVal) {
        if (player == PLAYER_A) {
        	players[PLAYER_B].boats--;
            if (players[PLAYER_B].boats == 0) {
                gameWon = true;
            }
        } else {
        	players[PLAYER_A].boats--;
            if (players[PLAYER_A].boats == 0) {
                gameWon = true;
            }
        }
    }
    return retVal;
}

bool determine_shot_state(unsigned char *shotMapTile, char shipMapTile, int player) {
    bool retVal = false;
    if (shipMapTile == BOAT && *shotMapTile == STILL) {
        *shotMapTile = HIT;
        retVal = true;
    } else if (*shotMapTile == STILL) {
        *shotMapTile = MISS;
    } else {
    	if (player == PLAYER_A) {
			players[PLAYER_B].boats++;
		} else {
			players[PLAYER_A].boats++;
		}
    	retVal = true;
    }
    return retVal;
}

void state_start (void) {
	INDEX = 0; // reset song index + other song vars
	TONE = 0;
	COUNT = 0;
	Save_Note = Song[0].note;
    return;
}

void state_p1_place (void) {
    // todo
    // poll inputs for position and normalize them, passing into draw cursor
    // position of cursor determines whether draw cursor is hori or vert, then
    // we draw the opposite map by itself

	player *p1 = &players[PLAYER_A];

	if (device_state.pc10) {
        if (place_ship(&p1->maps[SHIP], p1->boats > 2)) {
            p1->boats += p1->boats > 2 ? 2 : 1;
        }
		// maybe else for invalid ship placements
	}

    draw_board(draw_cursor(players[PLAYER_A].maps[SHIP], p1->boats > 2));
    return;
}

void state_p2_place (void) {
    // todo

	player *p2 = &players[PLAYER_B];

	if (device_state.pc10) {
        if (place_ship(&p2->maps[SHIP], p2->boats > 2)) {
            p2->boats += p2->boats > 2 ? 2 : 1;
        }
		// maybe else for invalid ship placements
	}

    draw_board(draw_cursor(players[PLAYER_B].maps[SHIP], p2->boats > 2));
    return;
}

void state_p1_turn (void) {
    // todo
    //
    // done
    if ((device_state.pc10 && !shoot(&players[PLAYER_A].maps[SHOT], players[PLAYER_B].maps[SHIP], PLAYER_A)) || gameWon) { turnEnded = true; }

    draw_board(draw_cursor(players[PLAYER_A].maps[SHOT], false));
    return;
}

void state_p2_turn (void) {
    // todo
    //
    // done
    if ((device_state.pc10 && !shoot(&players[PLAYER_B].maps[SHOT], players[PLAYER_A].maps[SHIP], PLAYER_B)) || gameWon) { turnEnded = true; }

    draw_board(draw_cursor(players[PLAYER_B].maps[SHOT], false));
    return;
}

void state_result (void) {
	INDEX = 0;
	Music_ON = 1;
    do {
    	input_poll();
    } while (!device_state.pc10); // Halt until button press transitions to next state
    Music_ON = 0;
    return;
}

void state_transition (void) {
    // todo
    //
    // done
    switch (next_state) {
        case STATE_START:
            if (device_state.pc11) {
            // todo
            }
            break;
        case STATE_P1_PLACE:
            break;
        case STATE_P2_PLACE:
            break;
        case STATE_P1_TURN:
            break;
        case STATE_P2_TURN:
            break;
        case STATE_RESULT:
            break;
        case STATE_TRANSITION:
            // should never happen
            break;
        default:
            // should never happen
            break;
    }
    return;
}

/**
 * helper to convert ascii characters to CHAR_ types defined in
 * `seg7.h`.
 */
static char ascii_to_seg7(char c) {
    if (c >= '0' && c <= '9') return CHAR_0 + (c - '0');
    if (c >= 'A' && c <= 'Z') return CHAR_A + (c - 'A');
    if (c >= 'a' && c <= 'z') return CHAR_A + (c - 'a');

    switch (c) {
        case '.': return DOT;
        case '=': return EQUAL;
        case '-': return DASH;
        case '_': return UNDER;
        default:  return SPACE;
    }
}

/**
 *  this might work?
 */
void scroll_message(char *message) {
	Animate_On = 0;

	// get length of message string
    int n = 0;
    while (message[n] != '\0' && n < MAX_MESSAGE_CHARS) n++;

	// Construct a new message array consisting of message padded with 10 spaces.
    for (int i = 0; i < 10; i++) {
        scroll_buffer[i] = SPACE;
    }
    for (int i = 10; i < n + 10; i++) {
        scroll_buffer[i] = ascii_to_seg7(message[i - 10]);
    }
    for (int i = n + 10; i < n + 20; i++) {
        scroll_buffer[i] = SPACE;
    }

    Message_Pointer = &scroll_buffer[0];
    Save_Pointer = &scroll_buffer[0];
    Message_Length = n + 20;
    Delay_msec = 200;
    Animate_On = 1;
}

