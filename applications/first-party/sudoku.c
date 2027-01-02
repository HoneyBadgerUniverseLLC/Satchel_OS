/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"

static const char puzzle[82] =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
static char board[81];
static void say(const mapp_api_t *a, const char *s) { a->display_print(s); }
static int digit(char c) { return c >= '1' && c <= '9' ? c - '0' : 0; }
static int valid(unsigned cell, int value) {
    unsigned row = 0, col = cell;
    while (col >= 9) { col -= 9; ++row; }
    for (unsigned i = 0; i < 9; ++i) {
        if ((i != col && digit(board[row * 9 + i]) == value) ||
            (i != row && digit(board[i * 9 + col]) == value)) return 0;
    }
    unsigned br = row < 3 ? 0 : row < 6 ? 3 : 6;
    unsigned bc = col < 3 ? 0 : col < 6 ? 3 : 6;
    for (unsigned r = br; r < br + 3; ++r)
        for (unsigned c = bc; c < bc + 3; ++c)
            if ((r != row || c != col) && digit(board[r * 9 + c]) == value) return 0;
    return 1;
}
static void draw(const mapp_api_t *a) {
    a->display_clear(); say(a, "SUDOKU / Beginner puzzle\n  123 456 789\n");
    for (unsigned r=0;r<9;r++) {
        if(r==0||r==3||r==6)say(a,"  +---+---+---+\n");
        char line[20]; unsigned p=0; line[p++]=(char)('1'+r);line[p++]=' ';
        for(unsigned c=0;c<9;c++){if(c==0||c==3||c==6)line[p++]='|';line[p++]=board[r*9+c];}
        line[p++]='|';line[p++]='\n';line[p]=0;say(a,line);
    }
    say(a,"  +---+---+---+\nSet: row col digit (e.g. 1 3 4)\nQ exit\n");
}
int32_t mapp_main(const mapp_api_t *a,int32_t argc,char **argv){
    (void)argc;(void)argv;
    if(!a||a->version<1||a->size<offsetof(mapp_api_t,capabilities)||!a->display_clear||!a->display_print||!a->keyboard_read_line)return -1;
    for(unsigned i=0;i<81;i++)board[i]=puzzle[i];
    char input[16];
    for(;;){draw(a);if(a->keyboard_read_line("Move: ",input,sizeof(input))<0)return 0;
        if((input[0]=='q'||input[0]=='Q')&&!input[1])return 0;
        unsigned r=0,c=0,v=0; if(input[0]<'1'||input[0]>'9'||input[1]!=' '||input[2]<'1'||input[2]>'9'||input[3]!=' '||input[4]<'1'||input[4]>'9'||input[5]){say(a,"Use row col digit.\n");(void)a->keyboard_read();continue;}
        r=(unsigned)(input[0]-'1');c=(unsigned)(input[2]-'1');v=(unsigned)(input[4]-'0');unsigned cell=r*9+c;
        if(puzzle[cell]!='0'){say(a,"That is a given clue.\n");(void)a->keyboard_read();continue;}
        char old=board[cell];board[cell]=input[4];if(!valid(cell,(int)v)){board[cell]=old;say(a,"That move conflicts with its row, column or box.\n");(void)a->keyboard_read();continue;}
        unsigned empty=0;for(unsigned i=0;i<81;i++)empty+=board[i]=='0';if(!empty){say(a,"Board filled! Check the completed solution.\n");(void)a->keyboard_read();}
    }
}
