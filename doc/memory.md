# Memory Management

I found several lifetimes for the objects allocated in weird: `Application`, `Room`, `Frame`, `Local call`.
Different memory management strategies: arena, pool allocator, free list

## Application

Here are the objects that exist throughout the application:

* dinky closures (unordered)
* preferences
* rooms (unordered)
* fonts (unordered)

## Room

* local threads (unordered)
* temporary entities

## Frame

* debug strings

## Misc

* VM values (unordered)
* frames of the callstack (ordered)
* ngpack values (unordered)
* compilation data (unordered)
* audio
* emitters (unordered)
* global threads (unordered)
* buttons (unordered)
* images