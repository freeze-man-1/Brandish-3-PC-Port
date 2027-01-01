// The two programs as a whole.
#pragma once
#include "machine.h"

namespace films {

enum class NextProgram : u16 { End = 0, Menu = 1, Game = 2, Opening = 3, Ending = 4 };

// `start`: what the resident program hands over: ax = data segment, bx = program segment, cx = its own, dx = what is wanted
class Program {
public:
    virtual ~Program() = default;
    virtual void run(const Registers &start) = 0;              // does not come back: the last service is Service::Run
    virtual void frame() = 0;                                  // to be called by the frame interrupt
};
extern bool wordsBelow;                            // the film that runs has words below its pictures
Program *makeFilms(Machine &);
Program *makeMenu(Machine &);
}
