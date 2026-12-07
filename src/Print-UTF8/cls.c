// ==========================================================================
//         ____            _                     _____           _
//        / ___| _   _ ___| |_ ___ _ __ ___     |_   _|__   ___ | |___
//        \___ \| | | / __| __/ _ \ '_ ` _ \ _____| |/ _ \ / _ \| / __|
//         ___) | |_| \__ \ ||  __/ | | | | |_____| | (_) | (_) | \__ \.
//        |____/ \__, |___/\__\___|_| |_| |_|     |_|\___/ \___/|_|___/
//               |___/
//                             --- System-Tools ---
//                  https://www.nntb.no/~dreibh/system-tools/
// ==========================================================================
//
// Clear Screen and Reset Terminal
// Copyright (C) 2019-2026 by Thomas Dreibholz
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
// Contact: thomas.dreibholz@gmail.com

#if defined(__sun)
#define __EXTENSIONS__ 1
#endif
#if !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif

#include <stdio.h>
#include <stdlib.h>

#if !defined(_WIN32)
#include <termios.h>
#include <unistd.h>
#else
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif
#endif


#if !defined(_WIN32)
// ###### Reset POSIX termios attributes on file descriptor #################
static void resetTermiosDescriptor(const int fileDescriptor)
{
   struct termios tty;
   if(tcgetattr(fileDescriptor, &tty) != 0) {
      return;
   }

   tty.c_iflag |= BRKINT | ICRNL | IXON;
   tty.c_iflag &= ~(tcflag_t)(IGNBRK | INLCR | IGNCR | IXOFF);
#ifdef IMAXBEL
   tty.c_iflag |= IMAXBEL;
#endif
#ifdef IUTF8
   tty.c_iflag |= IUTF8;
#endif
#ifdef IUCLC
   tty.c_iflag &= ~(tcflag_t)IUCLC;
#endif

   tty.c_oflag |= OPOST;
#ifdef ONLCR
   tty.c_oflag |= ONLCR;
#endif
#ifdef OCRNL
   tty.c_oflag &= ~(tcflag_t)OCRNL;
#endif
#ifdef ONOCR
   tty.c_oflag &= ~(tcflag_t)ONOCR;
#endif
#ifdef ONLRET
   tty.c_oflag &= ~(tcflag_t)ONLRET;
#endif
#ifdef OLCUC
   tty.c_oflag &= ~(tcflag_t)OLCUC;
#endif

   tty.c_cflag |= CREAD;

   tty.c_lflag |= ISIG | ICANON | IEXTEN | ECHO | ECHOE | ECHOK;
   tty.c_lflag &= ~(tcflag_t)(ECHONL | NOFLSH | TOSTOP);
#ifdef ECHOCTL
   tty.c_lflag |= ECHOCTL;
#endif
#ifdef ECHOKE
   tty.c_lflag |= ECHOKE;
#endif
#ifdef XCASE
   tty.c_lflag &= ~(tcflag_t)XCASE;
#endif

   tty.c_cc[VMIN]  = 1;
   tty.c_cc[VTIME] = 0;

   tcsetattr(fileDescriptor, TCSADRAIN, &tty);
}
#endif


// ###### Reset terminal ####################################################
static void resetTerminal(void)
{
#if !defined(_WIN32)
   const int fileDescriptors[] = { STDOUT_FILENO, STDIN_FILENO, STDERR_FILENO };
   for(size_t i = 0; i < sizeof(fileDescriptors) / sizeof(fileDescriptors[0]); ++i) {
      if(isatty(fileDescriptors[i]) != 0) {
         resetTermiosDescriptor(fileDescriptors[i]);
         break;
      }
   }
#else
   HANDLE hInput = GetStdHandle(STD_INPUT_HANDLE);
   if(hInput != INVALID_HANDLE_VALUE) {
      DWORD inputMode = 0;
      if(GetConsoleMode(hInput, &inputMode)) {
         inputMode |= ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT;
         inputMode &= ~(DWORD)ENABLE_VIRTUAL_TERMINAL_INPUT;
         SetConsoleMode(hInput, inputMode);
      }
   }

   HANDLE hOutput = GetStdHandle(STD_OUTPUT_HANDLE);
   if(hOutput != INVALID_HANDLE_VALUE) {
      DWORD outputMode = 0;
      if(GetConsoleMode(hOutput, &outputMode)) {
         outputMode |= ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT |
                       ENABLE_VIRTUAL_TERMINAL_PROCESSING;
         SetConsoleMode(hOutput, outputMode);
      }
   }
#endif
}


// ###### Main program ######################################################
int main(void)
{
   resetTerminal();
   fputs("\x1b" "c\x1b[H\x1b[2J", stdout);
   return (fflush(stdout) == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
