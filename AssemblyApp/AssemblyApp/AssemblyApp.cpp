#include <windows.h>
#include <mmsystem.h>                 // functions and MIDI types
#pragma comment(lib, "winmm.lib")     // links the Windows multimedia library
#define FB_W 320 //framebuffer width
#define FB_H 200 //framebuffer height
#define SCALE 3 //scale factor for the framebuffer

// Sound settings
unsigned char SOUND_REQUEST = 0; // 0 = no sound, 1 = paddle, 2 = wall, 3 = point (written by assembly)
HMIDIOUT midi = nullptr;
int sfxNote = 0, sfxFrames = 0; // current sounding effect and how many frames has left

const int FRAMES_PER_EIGHT = 11;

struct Note {
    unsigned char pitch;  // MIDI note
	unsigned char eigths; // how many eighth notes to hold this note
};

const Note MUSIC[] = {
    {70,1}, {79,4}, {77,1}, {79,1}, {77,3}, {75,2}, {70,1},
    {79,2}, {72,1}, {84,2}, {79,1}, {82,3}, {80,2}, {79,1},
    {77,3}, {79,2}, {74,1}, {75,3}, {72,3}, {70,1},
    {86,1}, {84,1}, {82,1}, {80,1}, {74,1}, {75,5}
};

void MidiSend(int status, int data1, int data2) {
    midiOutShortMsg(midi, status | (data1 << 8) | (data2 << 16));
}

void UpdateSound() {
	// Turn off the last effect when its frames are over
    if (sfxFrames > 0 && --sfxFrames == 0)
        MidiSend(0x80, sfxNote, 0);

    if (SOUND_REQUEST != 0) {
		if (sfxFrames > 0) MidiSend(0x80, sfxNote, 0); // cut the last effect if it is still sounding
        switch (SOUND_REQUEST) {
        case 1: sfxNote = 83; sfxFrames = 1; break; // paddle: high and short
        case 2: sfxNote = 71; sfxFrames = 1; break; // wall: more low
		case 3: sfxNote = 55; sfxFrames = 6; break; // point: low and long
        }
        MidiSend(0x90, sfxNote, 110);               // turn on the note
        SOUND_REQUEST = 0;
    }
}

int musicIndex = 0;      // current table note
int musicFrames = 0;     // frames that fit current note
int musicNote = 0;       // current sounding note (0 = none)

void UpdateMusic() {
    if (musicFrames > 0) { // current note still sounding
        musicFrames--;
        return;
    }
    
    if (musicNote) MidiSend(0x81, musicNote, 0); // turn off last note
    const Note& n = MUSIC[musicIndex];
    musicNote = n.pitch;
    musicFrames = n.eigths * FRAMES_PER_EIGHT - 1;
    if (musicNote) MidiSend(0x91, musicNote, 60); // turn on next note

    musicIndex = (musicIndex + 1) % (sizeof(MUSIC) / sizeof(MUSIC[0])); // return to the start
}

void StopMusic() {
    if (musicNote) MidiSend(0x81, musicNote, 0);
    musicNote = 0;
    musicIndex = 0;
    musicFrames = 0;
}

void InitSound() {
    midiOutOpen(&midi, MIDI_MAPPER, 0, 0, CALLBACK_NULL);
    MidiSend(0xC0, 80, 0);  // channel 0 (effects): instrument 80 = squared wave, 8-bits like
    MidiSend(0xC1, 0, 0);   // channel 1 (music): acustic piano
}

unsigned char framebuffer[FB_W * FB_H]; //framebuffer array that will hold the pixel data

void ClearScreen() {
    __asm {
        lea  edi, framebuffer; EDI = address of the first pixel
        mov  ecx, FB_W* FB_H; ECX = 64, 000 pixels
        mov  al, 00h; AL = color 0 (black), like BL = 00h in the DOS code
        rep  stosb; repeat ECX times : [EDI] = AL, EDI += 1
    }
}

// Data segment from ASM to C++ //
short WINDOW_WIDTH = 0x140; //DW 140h (320 decimal)
short WINDOW_HEIGHT = 0xC8; //DW 0C8h (200 decimal)
short WINDOW_BOUNDS = 6;

short BALL_ORIGINAL_X = 0xA0;
short BALL_ORIGINAL_Y = 0x64;
short BALL_X = BALL_ORIGINAL_X;
short BALL_Y = BALL_ORIGINAL_Y;
short BALL_SIZE = 4;
short BALL_VELOCITY_X = 9;
short BALL_VELOCITY_Y = 4;

short PADDLE_WIDTH = 5;
short PADDLE_HEIGHT = 0x1F;
short PADDLE_LEFT_X = 0x0A;
short PADDLE_LEFT_Y = 0x0A;
short PADDLE_RIGHT_X = 0x130;
short PADDLE_RIGHT_Y = 0x0A;
short PADDLE_VELOCITY = 5;
// Key configuration that replaces short 16h in asm
short KEY_W = 0;
short KEY_S = 0;
short KEY_O = 0;
short KEY_L = 0;
// 1 = key is held down
bool running = true; // if running is true, the game loop continues; if false, the game loop ends

// Player points
unsigned char PLAYER_ONE_POINTS = 0; // LEFT PLAYER SCORE
unsigned char PLAYER_TWO_POINTS = 0; // RIGHT PLAYER SCORE
unsigned char WINNER_INDEX = 0; // 1 or 2 when someone wins
unsigned char GAME_ACTIVE = 1; //1 = playing 0 = game over
char TEXT_PLAYER_ONE_POINTS[] = "0";
char TEXT_PLAYER_TWO_POINTS[] = "0";
unsigned char CURSOR_ROW = 0;
unsigned char CURSOR_COL = 0;
char* STRING_PTR = nullptr;
unsigned char CURRENT_SCENE = 0;
unsigned char EXITING_GAME = 0;
unsigned char AI_CONTROLLED = 0;
short AI_DEADZONE = 0x03; // DW 03h -> margen (px) en el que la IA no mueve la paleta
short  AI_PADDLE_VELOCITY = 0x04;// DW 02h -> velocidad de la paleta de la IA
unsigned char BALL_SERVE_DELAY = 0x12;// DB 12h -> cuadros de espera antes de mover la pelota
char TEXT_GAME_OVER_TITLE[] = "GAME OVER";
char TEXT_GAME_OVER_WINNER[] = "Player 0 won!";
char TEXT_GAME_OVER_PLAY_AGAIN[] = "Press R to play again";
char TEXT_GAME_OVER_MAIN_MENU[] = "Press E to exit to main menu";
char TEXT_MAIN_MENU_TITLE[] = "PONG ASSEMBLY | MAIN MENU";
char TEXT_MAIN_MENU_SINGLEPLAYER[] = "SINGLEPLAYER - S KEY";
char TEXT_MAIN_MENU_MULTIPLAYER[] = "MULTIPLAYER - M KEY";
char TEXT_MAIN_MENU_EXIT[] = "EXIT GAME - E KEY";
char TEXT_CREDITS_1[] = "Project by Mariana Flores,";
char TEXT_CREDITS_2[] = "Elihu Ibarra & Leonardo Piedras";
unsigned char KEY_PRESSED = 0;
char TEXT_GAME_HINT_ESC[] = "ESC - MENU";
char TEXT_MODE_SINGLEPLAYER[] = "SINGLEPLAYER";
char TEXT_MODE_MULTIPLAYER[] = "MULTIPLAYER";
void MoveBall();
void MovePaddles();
void DrawString();
void DrawUI();
void DrawBall();
void DrawPaddles();


// One glyph: which character it is + its 8x8 picture (1 byte per row, bit 7 = leftmost pixel)
struct Glyph {
    char character;
    unsigned char rows[8];
};

// Only the characters the game uses. Lowercase is drawn as uppercase (see DrawString).
const Glyph GLYPHS[] = {
    {'!', {0x18,0x18,0x18,0x18,0x00,0x00,0x18,0x00}},
    {'&', {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}},
    {',', {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}},
    {'-', {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}},
    {'|', {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}},
    {'0', {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00}},
    {'1', {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}},
    {'2', {0x3C,0x66,0x06,0x0C,0x30,0x60,0x7E,0x00}},
    {'3', {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}},
    {'4', {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00}},
    {'5', {0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}},
    {'6', {0x3C,0x66,0x60,0x7C,0x66,0x66,0x3C,0x00}},
    {'7', {0x7E,0x66,0x0C,0x18,0x18,0x18,0x18,0x00}},
    {'8', {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00}},
    {'9', {0x3C,0x66,0x66,0x3E,0x06,0x66,0x3C,0x00}},
    {'A', {0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00}},
    {'B', {0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00}},
    {'C', {0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00}},
    {'D', {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}},
    {'E', {0x7E,0x60,0x60,0x7C,0x60,0x60,0x7E,0x00}},
    {'F', {0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x00}},
    {'G', {0x3C,0x66,0x60,0x6E,0x66,0x66,0x3C,0x00}},
    {'H', {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00}},
    {'I', {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}},
    {'J', {0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x38,0x00}},
    {'K', {0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00}},
    {'L', {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00}},
    {'M', {0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}},
    {'N', {0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00}},
    {'O', {0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}},
    {'P', {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}},
    {'Q', {0x3C,0x66,0x66,0x66,0x66,0x3C,0x0E,0x00}},
    {'R', {0x7C,0x66,0x66,0x7C,0x78,0x6C,0x66,0x00}},
    {'S', {0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00}},
    {'T', {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}},
    {'U', {0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}},
    {'V', {0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00}},
    {'W', {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}},
    {'X', {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00}},
    {'Y', {0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00}},
    {'Z', {0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}}
};

// FONT[c] = glyph of ASCII code c. Global arrays start as all zeros, so missing characters
// (like the space) are drawn as blank cells.
unsigned char FONT[128][8];

// Copies each glyph from the list into its slot in FONT. Call once at start-up.
void InitFont() {
    int count = sizeof(GLYPHS) / sizeof(GLYPHS[0]);      // number of glyphs in the list
    for (int g = 0; g < count; g++) {
        unsigned char c = (unsigned char)GLYPHS[g].character;
        for (int row = 0; row < 8; row++) {
            FONT[c][row] = GLYPHS[g].rows[row];
        }
    }
}

void ResetBallPosition() {
    __asm {
        mov ax, BALL_ORIGINAL_X
        mov BALL_X, ax
        mov ax, BALL_ORIGINAL_Y
        mov BALL_Y, ax
        mov BALL_SERVE_DELAY, 12h; NEW reiniciar la espera del saque
    }
}

void UpdateTextPlayerOnePoints() {
    __asm {
        xor ax, ax; AX = 0
        mov  al, PLAYER_ONE_POINTS; ej.AL = 2
        add  al, 30h; numero->ASCII: 2 + 30h = 32h = '2'
        mov  byte ptr[TEXT_PLAYER_ONE_POINTS], al; primer caracter del texto = '2'
    }
}

void UpdateTextPlayerTwoPoints(){
    __asm {
        xor ax, ax; AX = 0
        mov  al, PLAYER_TWO_POINTS
        add  al, 30h
        mov  byte ptr[TEXT_PLAYER_TWO_POINTS], al

    }

}


void UpdateWinnerText() {
    __asm {
        mov  al, WINNER_INDEX; AL = 1 o 2
        add  al, 30h; AL = '1' o '2'
        mov  byte ptr[TEXT_GAME_OVER_WINNER + 7], al; reemplazar el '0' de "Player 0 won!"
    }
    
}

void DrawGameOverMenu() {
    __asm {
        call ClearScreen; CALL CLEAR_SCREEN

        ; Titulo del menu de Game Over
        mov  CURSOR_ROW, 04h
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_GAME_OVER_TITLE
        mov  STRING_PTR, eax
        call DrawString

        ; Ganador
        mov  CURSOR_ROW, 06h
        mov  CURSOR_COL, 04h
        call UpdateWinnerText; CALL UDPATE_WINNER_TEXT
        lea  eax, TEXT_GAME_OVER_WINNER
        mov  STRING_PTR, eax
        call DrawString

        ; Jugar de nuevo
        mov  CURSOR_ROW, 08h
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_GAME_OVER_PLAY_AGAIN
        mov  STRING_PTR, eax
        call DrawString

        ; Menu principal
        mov  CURSOR_ROW, 0Ah
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_GAME_OVER_MAIN_MENU
        mov  STRING_PTR, eax
        call DrawString

        ; Was: MOV AH, 00h / INT 16h(esperar tecla)->revisar la tecla de este cuadro
        mov  al, KEY_PRESSED
        cmp  al, 'R'
        je   RESTART_GAME
        cmp  al, 'r'
        je   RESTART_GAME
        cmp  al, 'E'
        je   EXIT_TO_MAIN_MENU
        cmp  al, 'e'
        je   EXIT_TO_MAIN_MENU
        jmp  END_GAME_OVER_MENU; instead of RET

        RESTART_GAME :
        mov  GAME_ACTIVE, 01h
            jmp  END_GAME_OVER_MENU; instead of RET

            EXIT_TO_MAIN_MENU :
        mov  GAME_ACTIVE, 00h
            mov  CURRENT_SCENE, 00h

            END_GAME_OVER_MENU :
        nop
    }
}

void DrawMainMenu() {
    __asm {
        call ClearScreen

        mov  CURSOR_ROW, 04h; Titulo
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_MAIN_MENU_TITLE
        mov  STRING_PTR, eax
        call DrawString

        mov  CURSOR_ROW, 06h; Un jugador
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_MAIN_MENU_SINGLEPLAYER
        mov  STRING_PTR, eax
        call DrawString

        mov  CURSOR_ROW, 08h; Multijugador
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_MAIN_MENU_MULTIPLAYER
        mov  STRING_PTR, eax
        call DrawString

        mov  CURSOR_ROW, 0Ah; Salir
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_MAIN_MENU_EXIT
        mov  STRING_PTR, eax
        call DrawString

        mov  CURSOR_ROW, 0Dh; Creditos 1
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_CREDITS_1
        mov  STRING_PTR, eax
        call DrawString

        mov  CURSOR_ROW, 0Fh; Creditos 2
        mov  CURSOR_COL, 04h
        lea  eax, TEXT_CREDITS_2
        mov  STRING_PTR, eax
        call DrawString

        ; Was MAIN_MENU_WAIT_FOR_KEY : MOV AH, 00h / INT 16h
        mov  al, KEY_PRESSED
        cmp  al, 'S'
        je   START_SINGLEPLAYER
        cmp  al, 's'
        je   START_SINGLEPLAYER
        cmp  al, 'M'
        je   START_MULTIPLAYER
        cmp  al, 'm'
        je   START_MULTIPLAYER
        cmp  al, 'E'
        je   EXIT_GAME
        cmp  al, 'e'
        je   EXIT_GAME
        jmp  END_MAIN_MENU; was JMP MAIN_MENU_WAIT_FOR_KEY : we don't block,
        ; the next frame checks again

        START_SINGLEPLAYER :
        mov  CURRENT_SCENE, 01h
            mov  GAME_ACTIVE, 01h
            mov  AI_CONTROLLED, 01h
            jmp  END_MAIN_MENU

            START_MULTIPLAYER :
        mov  CURRENT_SCENE, 01h
            mov  GAME_ACTIVE, 01h
            mov  AI_CONTROLLED, 00h
            jmp  END_MAIN_MENU

            EXIT_GAME :
        mov  EXITING_GAME, 01h

            END_MAIN_MENU :
        nop
    }
}

// Equivalent to CONCLUDE_EXIT_GAME: INT 10h (back to text mode) + INT 21h AH=4Ch (end the program) in Assembly (DOSBox).
// In Windows we just end the main loop; main() returns and the OS closes the process.
void ConcludeExitGame(){
    __asm {
        mov byte ptr running, 0
    }
}

// Exits the game if the ESC key is pressed during gameplay.
void CheckExitDuringGame() {
    __asm {
        cmp  KEY_PRESSED, 1Bh; se presiono ESC ? (VK_ESCAPE = 1Bh)
        jne  END_CHECK_EXIT_DURING_GAME

        mov  PLAYER_ONE_POINTS, 00h; reiniciar marcador
        mov  PLAYER_TWO_POINTS, 00h
        call UpdateTextPlayerOnePoints; el texto vuelve a "0"
        call UpdateTextPlayerTwoPoints
        call ResetBallPosition; pelota al centro + retraso de saque
        mov  CURRENT_SCENE, 00h; escena 0 = menu principal

        END_CHECK_EXIT_DURING_GAME :
        nop
    }
}

void MoveBall() {
    __asm {
        ; Saque: esperar BALL_SERVE_DELAY cuadros antes de mover la pelota
        cmp  BALL_SERVE_DELAY, 00h
        je   START_BALL_MOVEMENT
        dec  BALL_SERVE_DELAY; un cuadro menos
        jmp  EXIT_MOVE_BALL; instead of RET

        START_BALL_MOVEMENT :
        ; Mover la pelota horizontalmente
        mov  ax, BALL_VELOCITY_X
        add  BALL_X, ax

        ; Limite izquierdo(BALL_X < WINDOW_BOUNDS)
        mov  ax, WINDOW_BOUNDS
        cmp  BALL_X, ax
        jl   GIVE_POINT_TO_PLAYER_TWO

        ; Limite derecho(BALL_X > WINDOW_WIDTH - BALL_SIZE - WINDOW_BOUNDS)
        mov  ax, WINDOW_WIDTH
        sub  ax, BALL_SIZE
        sub  ax, WINDOW_BOUNDS
        cmp  BALL_X, ax
        jg   GIVE_POINT_TO_PLAYER_ONE
        jmp  MOVE_BALL_VERTICALLY
         
        GIVE_POINT_TO_PLAYER_ONE :
        inc  PLAYER_ONE_POINTS; puntaje jugador 1 + 1
            mov SOUND_REQUEST, 03h
            call ResetBallPosition; CALL RESET_BALL_POSITION
            call UpdateTextPlayerOnePoints; CALL UPDATE_TEXT_PLAYER_ONE_POINTS
            cmp  PLAYER_ONE_POINTS, 05h; ¿llego a 5 puntos ?
            jge  GAME_OVER
            jmp  EXIT_MOVE_BALL; instead of RET

            GIVE_POINT_TO_PLAYER_TWO :
        inc  PLAYER_TWO_POINTS
            mov SOUND_REQUEST, 03h
            call ResetBallPosition
            call UpdateTextPlayerTwoPoints
            cmp  PLAYER_TWO_POINTS, 05h
            jge  GAME_OVER
            jmp  EXIT_MOVE_BALL; instead of RET

            GAME_OVER : ; algun jugador tiene 5 puntos
            cmp  PLAYER_ONE_POINTS, 05h
            jnl  WINNER_IS_PLAYER_ONE
            jmp  WINNER_IS_PLAYER_TWO

            WINNER_IS_PLAYER_ONE :
        mov  WINNER_INDEX, 01h
            jmp  CONTINUE_GAME_OVER

            WINNER_IS_PLAYER_TWO :
        mov  WINNER_INDEX, 02h

            CONTINUE_GAME_OVER :
        mov  PLAYER_ONE_POINTS, 00h; reiniciar puntajes
            mov  PLAYER_TWO_POINTS, 00h
            call UpdateTextPlayerOnePoints
            call UpdateTextPlayerTwoPoints
            mov  GAME_ACTIVE, 00h; detener el juego
            jmp  EXIT_MOVE_BALL

            MOVE_BALL_VERTICALLY :
        mov  ax, BALL_VELOCITY_Y
            add  BALL_Y, ax

            ; Limite superior
            mov  ax, WINDOW_BOUNDS
            cmp  BALL_Y, ax
            jl   NEG_VELOCITY_Y

            ; Limite inferior
            mov  ax, WINDOW_HEIGHT
            sub  ax, BALL_SIZE
            sub  ax, WINDOW_BOUNDS
            cmp  BALL_Y, ax
            jg   NEG_VELOCITY_Y

            ; Colision con la paleta derecha
            mov  ax, BALL_X
            add  ax, BALL_SIZE
            cmp  ax, PADDLE_RIGHT_X
            jng  CHECK_COLLISION_WITH_LEFT_PADDLE

            mov  ax, PADDLE_RIGHT_X
            add  ax, PADDLE_WIDTH
            cmp  BALL_X, ax
            jnl  CHECK_COLLISION_WITH_LEFT_PADDLE

            mov  ax, BALL_Y
            add  ax, BALL_SIZE
            cmp  ax, PADDLE_RIGHT_Y
            jng  CHECK_COLLISION_WITH_LEFT_PADDLE

            mov  ax, PADDLE_RIGHT_Y
            add  ax, PADDLE_HEIGHT
            cmp  BALL_Y, ax
            jnl  CHECK_COLLISION_WITH_LEFT_PADDLE

            jmp  NEG_VELOCITY_X

            CHECK_COLLISION_WITH_LEFT_PADDLE :
        mov  ax, BALL_X
            add  ax, BALL_SIZE
            cmp  ax, PADDLE_LEFT_X
            jng  EXIT_MOVE_BALL

            mov  ax, PADDLE_LEFT_X
            add  ax, PADDLE_WIDTH
            cmp  BALL_X, ax
            jnl  EXIT_MOVE_BALL

            mov  ax, BALL_Y
            add  ax, BALL_SIZE
            cmp  ax, PADDLE_LEFT_Y
            jng  EXIT_MOVE_BALL

            mov  ax, PADDLE_LEFT_Y
            add  ax, PADDLE_HEIGHT
            cmp  BALL_Y, ax
            jnl  EXIT_MOVE_BALL

            jmp  NEG_VELOCITY_X

            NEG_VELOCITY_Y :
        mov SOUND_REQUEST, 02h
        neg  BALL_VELOCITY_Y
            jmp  EXIT_MOVE_BALL; instead of RET

            NEG_VELOCITY_X :
        mov SOUND_REQUEST, 01h
        neg  BALL_VELOCITY_X

            EXIT_MOVE_BALL : ; the single exit point
            nop
    }
}

// New: replaces INT 16h. Fills the KEY_ variables for the assembly to use.
void ReadKeys() {
    KEY_W = (GetAsyncKeyState('W') & 0x8000) ? 1 : 0;
    KEY_S = (GetAsyncKeyState('S') & 0x8000) ? 1 : 0;
    KEY_O = (GetAsyncKeyState('O') & 0x8000) ? 1 : 0;
    KEY_L = (GetAsyncKeyState('L') & 0x8000) ? 1 : 0;
    
}

bool keyWasDown[256] = {};
void ReadKeyPressed() {
    const char menuKeys[] = { 'R','E','S','M', VK_ESCAPE};
    KEY_PRESSED = 0;
    for (int i = 0; i < 5; i++) {
        char k = menuKeys[i];
        bool isDown = (GetAsyncKeyState(k) & 0x8000) != 0;
        if (isDown && !keyWasDown[k]) {
            KEY_PRESSED = k;
        }
        keyWasDown[k] = isDown;
    }
}



// Equivalent to MOVE_PADDLES in Assembly (DOSBox)
void MovePaddles() {
    __asm {
        ; ---- - Paleta izquierda---- -
        cmp  KEY_W, 1
        je   MOVE_LEFT_PADDLE_UP
        cmp  KEY_S, 1
        je   MOVE_LEFT_PADDLE_DOWN
        jmp  CHECK_RIGHT_PADDLE_MOVEMENT

        MOVE_LEFT_PADDLE_UP :
        mov  ax, PADDLE_VELOCITY
            sub  PADDLE_LEFT_Y, ax
            mov  ax, WINDOW_BOUNDS
            cmp  PADDLE_LEFT_Y, ax
            jl   FIX_PADDLE_LEFT_TOP_POSITION
            jmp  CHECK_RIGHT_PADDLE_MOVEMENT
            FIX_PADDLE_LEFT_TOP_POSITION :
        mov  PADDLE_LEFT_Y, ax
            jmp  CHECK_RIGHT_PADDLE_MOVEMENT

            MOVE_LEFT_PADDLE_DOWN :
        mov  ax, PADDLE_VELOCITY
            add  PADDLE_LEFT_Y, ax
            mov  ax, WINDOW_HEIGHT
            sub  ax, WINDOW_BOUNDS
            sub  ax, PADDLE_HEIGHT
            cmp  PADDLE_LEFT_Y, ax
            jg   FIX_PADDLE_LEFT_BOTTOM_POSITION
            jmp  CHECK_RIGHT_PADDLE_MOVEMENT
            FIX_PADDLE_LEFT_BOTTOM_POSITION :
        mov  PADDLE_LEFT_Y, ax

            ; ---- - Paleta derecha---- -
            CHECK_RIGHT_PADDLE_MOVEMENT:
        cmp  AI_CONTROLLED, 01h
            je   CONTROL_BY_AI

            CHECK_FOR_KEYS : ; controlada por el jugador(O / L)
            cmp  KEY_O, 1
            je   MOVE_RIGHT_PADDLE_UP
            cmp  KEY_L, 1
            je   MOVE_RIGHT_PADDLE_DOWN
            jmp  EXIT_PADDLE_MOVEMENT

            CONTROL_BY_AI : ; controlada por la IA
            cmp  BALL_VELOCITY_X, 00h; la pelota se aleja : la IA no se mueve
            jl   EXIT_PADDLE_MOVEMENT

            mov  ax, PADDLE_HEIGHT
            shr  ax, 1; AX = mitad de la altura de la paleta
            add  ax, PADDLE_RIGHT_Y; AX = centro de la paleta

            mov  bx, BALL_SIZE
            shr  bx, 1; BX = mitad del tamano de la pelota
            add  bx, BALL_Y; BX = centro de la pelota

            sub  bx, ax; BX = distancia(+abajo, -arriba)

            cmp  bx, AI_DEADZONE; mas abajo que el margen->bajar
            jg   AI_MOVE_RIGHT_PADDLE_DOWN

            mov  ax, AI_DEADZONE
            neg  ax; AX = -margen
            cmp  bx, ax; mas arriba que el margen->subir
            jl   AI_MOVE_RIGHT_PADDLE_UP

            jmp  EXIT_PADDLE_MOVEMENT; centrada: no moverla

            MOVE_RIGHT_PADDLE_UP : ; jugador: velocidad 5
            mov  ax, PADDLE_VELOCITY
            jmp  APPLY_RIGHT_PADDLE_UP
            AI_MOVE_RIGHT_PADDLE_UP : ; IA: velocidad 2
            mov  ax, AI_PADDLE_VELOCITY
            APPLY_RIGHT_PADDLE_UP : ; codigo compartido
            sub  PADDLE_RIGHT_Y, ax
            mov  ax, WINDOW_BOUNDS
            cmp  PADDLE_RIGHT_Y, ax
            jl   FIX_PADDLE_RIGHT_TOP_POSITION
            jmp  EXIT_PADDLE_MOVEMENT
            FIX_PADDLE_RIGHT_TOP_POSITION :
        mov  PADDLE_RIGHT_Y, ax
            jmp  EXIT_PADDLE_MOVEMENT

            MOVE_RIGHT_PADDLE_DOWN :
        mov  ax, PADDLE_VELOCITY
            jmp  APPLY_RIGHT_PADDLE_DOWN
            AI_MOVE_RIGHT_PADDLE_DOWN :
        mov  ax, AI_PADDLE_VELOCITY
            APPLY_RIGHT_PADDLE_DOWN :
        add  PADDLE_RIGHT_Y, ax
            mov  ax, WINDOW_HEIGHT
            sub  ax, WINDOW_BOUNDS
            sub  ax, PADDLE_HEIGHT
            cmp  PADDLE_RIGHT_Y, ax
            jg   FIX_PADDLE_RIGHT_BOTTOM_POSITION
            jmp  EXIT_PADDLE_MOVEMENT
            FIX_PADDLE_RIGHT_BOTTOM_POSITION :
        mov  PADDLE_RIGHT_Y, ax

            EXIT_PADDLE_MOVEMENT :
        nop
    }
}

// Replaces INT 10h AH=02h + INT 21h AH=09h.
// Draws the string at STRING_PTR, starting at text cell (CURSOR_ROW, CURSOR_COL).
// Each cell is 8x8 pixels, like the 40x25 text grid of video mode 0Dh.
void DrawString() {
    __asm {
        mov   esi, STRING_PTR; ESI->first character(like DX in DOS)

        NEXT_CHAR:
        movzx eax, byte ptr[esi]; EAX = current character
            cmp   al, 0; '\0' = end of string(DOS used '$')
            je    END_STRING

            ; --- lowercase->uppercase: 'a'..'z' -> 'A'..'Z' -- -
            cmp   al, 'a'
            jb    LOOKUP_GLYPH
            cmp   al, 'z'
            ja    LOOKUP_GLYPH
            sub   al, 20h; 'a' (61h) - 20h = 'A' (41h)

            LOOKUP_GLYPH:
        cmp   al, 7Fh; outside the ASCII table->skip
            ja    ADVANCE_CURSOR

            ; --- EBX->glyph = FONT + character * 8 -- -
            lea   ebx, FONT
            shl   eax, 3; EAX = character code * 8
            add   ebx, eax
        
            ; --- EDI->top - left pixel of the cell-- -
            movzx edi, CURSOR_ROW
            shl   edi, 3; y = row * 8
            imul  edi, edi, FB_W; EDI = y * 320
            movzx eax, CURSOR_COL
            shl   eax, 3; x = col * 8
            add   edi, eax; EDI = y * 320 + x
            lea   eax, framebuffer
            add   edi, eax; EDI = address of that pixel

            mov   dh, 8; 8 rows per character
            ROW_LOOP :
        mov   dl, byte ptr[ebx]; DL = bit pattern of this row
            mov   ecx, 0; column 0..7
            COL_LOOP:
        test  dl, 80h; is the leftmost bit 1 ?
            jz    SKIP_PIXEL
            mov   byte ptr[edi + ecx], 0Fh; white pixel
            SKIP_PIXEL :
        shl   dl, 1; move the next bit into bit 7
            inc   ecx
            cmp   ecx, 8
            jl    COL_LOOP

            inc   ebx; next row of the glyph
            add   edi, FB_W; next pixel row on screen
            dec   dh
            jnz   ROW_LOOP

            ADVANCE_CURSOR :
        inc   CURSOR_COL; the DOS cursor also moves right
            inc   esi; next character
            jmp   NEXT_CHAR

            END_STRING :
        nop
    }
}

// Equivalent to DRAW_UI in Assembly (DOSBox)
void DrawUI() {
    __asm {
        ; Texto del puntaje del jugador 1
        mov  CURSOR_ROW, 04h; MOV DH, 04h(fila)
        mov  CURSOR_COL, 06h; MOV DL, 06h(columna)
        lea  eax, TEXT_PLAYER_ONE_POINTS; LEA DX, TEXT_PLAYER_ONE_POINTS
        mov  STRING_PTR, eax
        call DrawString; MOV AH, 09h / INT 21h

        ; Texto del puntaje del jugador 2
        mov  CURSOR_ROW, 04h
        mov  CURSOR_COL, 1Fh
        lea  eax, TEXT_PLAYER_TWO_POINTS
        mov  STRING_PTR, eax
        call DrawString

        ; Ayuda: ESC para volver al menú
        mov CURSOR_ROW, 17h
        mov CURSOR_COL, 0Fh
        lea eax, TEXT_GAME_HINT_ESC
        mov STRING_PTR,eax
        call DrawString

        ; Modo de juego(arriba al centro)
        mov  CURSOR_ROW, 01h; fila 1, arriba de los puntajes
        mov  CURSOR_COL, 0Eh; columna 14, centrado aprox.
        cmp  AI_CONTROLLED, 01h; 1 = un jugador(IA)
        je   UI_MODE_SINGLEPLAYER
        lea  eax, TEXT_MODE_MULTIPLAYER
        jmp  UI_DRAW_MODE
        UI_MODE_SINGLEPLAYER :
        lea  eax, TEXT_MODE_SINGLEPLAYER
            UI_DRAW_MODE :
        mov  STRING_PTR, eax
            call DrawString
    }
}

// Equivalent to DRAW_BALL in Assembly (DOSBox)
void DrawBall() {
    __asm {
        mov  cx, BALL_X; columna inicial(x)
        mov  dx, BALL_Y; linea inicial(y)

        DRAW_BALL_HORIZONTAL:
        ; --- replaces INT 10h / AH = 0Ch, AL = 0Fh-- -
            movzx eax, dx; EAX = y(16 -> 32 bits)
            imul  eax, eax, FB_W; EAX = y * 320
            movzx esi, cx; ESI = x
            add   eax, esi; EAX = y * 320 + x
            mov   byte ptr framebuffer[eax], 0Fh; color 0Fh = white
            ; ---------------------------------------- -

            inc  cx
            mov  ax, cx
            sub  ax, BALL_X
            cmp  ax, BALL_SIZE
            jng  DRAW_BALL_HORIZONTAL

            mov  cx, BALL_X
            inc  dx
            mov  ax, dx
            sub  ax, BALL_Y
            cmp  ax, BALL_SIZE
            jng  DRAW_BALL_HORIZONTAL
    }
}


// Equivalent to DRAW_PADDLES in Assembly (DOSBox)
void DrawPaddles() {
    __asm {
        ; ---- - Paleta izquierda---- -
        mov  cx, PADDLE_LEFT_X
        mov  dx, PADDLE_LEFT_Y

        DRAW_PADDLE_LEFT_HORIZONTAL :
        movzx eax, dx
            imul  eax, eax, FB_W
            movzx esi, cx
            add   eax, esi
            mov   byte ptr framebuffer[eax], 0Fh

            inc  cx
            mov  ax, cx
            sub  ax, PADDLE_LEFT_X
            cmp  ax, PADDLE_WIDTH
            jng  DRAW_PADDLE_LEFT_HORIZONTAL

            mov  cx, PADDLE_LEFT_X
            inc  dx
            mov  ax, dx
            sub  ax, PADDLE_LEFT_Y
            cmp  ax, PADDLE_HEIGHT
            jng  DRAW_PADDLE_LEFT_HORIZONTAL

            ; ---- - Paleta derecha---- -
            mov  cx, PADDLE_RIGHT_X
            mov  dx, PADDLE_RIGHT_Y

            DRAW_PADDLE_RIGHT_HORIZONTAL :
        movzx eax, dx
            imul  eax, eax, FB_W
            movzx esi, cx
            add   eax, esi
            mov   byte ptr framebuffer[eax], 0Fh

            inc  cx
            mov  ax, cx
            sub  ax, PADDLE_RIGHT_X
            cmp  ax, PADDLE_WIDTH
            jng  DRAW_PADDLE_RIGHT_HORIZONTAL

            mov  cx, PADDLE_RIGHT_X
            inc  dx
            mov  ax, dx
            sub  ax, PADDLE_RIGHT_Y
            cmp  ax, PADDLE_HEIGHT
            jng  DRAW_PADDLE_RIGHT_HORIZONTAL
    }
}

void RunFrame() {
    __asm {
        cmp  EXITING_GAME, 01h
        je   START_EXIT_PROCESS
        cmp  CURRENT_SCENE, 00h
        je   SHOW_MAIN_MENU
        cmp  GAME_ACTIVE, 00h
        je   SHOW_GAME_OVER

        ; Juego activo : el mismo orden que en DOS
        call CheckExitDuringGame; NUEVO: ESC->menu principal
        cmp  CURRENT_SCENE, 00h; salimos al menu ?
        je   END_FRAME; no mover ni dibujar la partida este cuadro
        call ClearScreen
        call MoveBall
        call DrawBall
        call MovePaddles
        call DrawPaddles
        call DrawUI
        jmp  END_FRAME; was JMP CHECK_TIME

        SHOW_GAME_OVER :
        call DrawGameOverMenu
            jmp  END_FRAME

            SHOW_MAIN_MENU :
        call DrawMainMenu
            jmp  END_FRAME

            START_EXIT_PROCESS :
        call ConcludeExitGame

            END_FRAME :
        nop
    }
}

// ===================== WINDOW (boilerplate) =====================
// Function to let Windows communicate with the game window
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_DESTROY) {           // User pressed x
        running = false;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);   
}

HWND CreateGameWindow() {
    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"PongWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClass(&wc);

    RECT r = { 0, 0, FB_W * SCALE, FB_H * SCALE };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);

    return CreateWindow(L"PongWindow", L"Pong - x86 Assembly",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top,
        nullptr, nullptr, wc.hInstance, nullptr);
}

// Copies the framebuffer to the window (stretched to fit)
// Header + 16-color table (mode 0Dh = 16 colors)
struct BITMAPINFO16 {
    BITMAPINFOHEADER header;
    RGBQUAD colors[16];
};

// EGA palette. RGBQUAD order is { Blue, Green, Red, 0 }
const RGBQUAD EGA_PALETTE[16] = {
    {0x00,0x00,0x00,0}, {0xAA,0x00,0x00,0}, {0x00,0xAA,0x00,0}, {0xAA,0xAA,0x00,0}, // 0 black, 1 blue, 2 green, 3 cyan
    {0x00,0x00,0xAA,0}, {0xAA,0x00,0xAA,0}, {0x00,0x55,0xAA,0}, {0xAA,0xAA,0xAA,0}, // 4 red, 5 magenta, 6 brown, 7 light gray
    {0x55,0x55,0x55,0}, {0xFF,0x55,0x55,0}, {0x55,0xFF,0x55,0}, {0xFF,0xFF,0x55,0}, // 8 dark gray, 9 light blue, 10 light green, 11 light cyan
    {0x55,0x55,0xFF,0}, {0xFF,0x55,0xFF,0}, {0x55,0xFF,0xFF,0}, {0xFF,0xFF,0xFF,0}  // 12 light red, 13 light magenta, 14 yellow, 15 white
};

// Copies the framebuffer to the window, translating color numbers through the palette
void Present(HWND hwnd) {
    BITMAPINFO16 bmi = {};
    bmi.header.biSize = sizeof(BITMAPINFOHEADER);
    bmi.header.biWidth = FB_W;
    bmi.header.biHeight = -FB_H;      // Negative = row 0 at the top, like VGA
    bmi.header.biPlanes = 1;
    bmi.header.biBitCount = 8;        // 1 byte per pixel
    bmi.header.biCompression = BI_RGB;
    bmi.header.biClrUsed = 16;        // Our table has 16 colors
    for (int i = 0; i < 16; i++) bmi.colors[i] = EGA_PALETTE[i];

    HDC hdc = GetDC(hwnd);
    RECT rc;
    GetClientRect(hwnd, &rc);
    StretchDIBits(hdc, 0, 0, rc.right, rc.bottom, 0, 0, FB_W, FB_H,
        framebuffer, (BITMAPINFO*)&bmi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(hwnd, hdc);
}

int main()
{
    InitFont(); // Builds the font table once
    HWND hwnd = CreateGameWindow();
    InitSound();
    while (running) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        ReadKeys();
        ReadKeyPressed();
        RunFrame();
        UpdateSound();
        if (CURRENT_SCENE == 1 && GAME_ACTIVE == 1) {
            UpdateMusic();
        }
        else {
            StopMusic();
        }
        Present(hwnd);
        Sleep(55);
    }
    midiOutReset(midi);
    midiOutClose(midi);
    return 0;
}