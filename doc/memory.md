# Memory Management

I found several lifetimes for the objects allocated in weird: `Application`, `Room`, `Frame`, `Local call`.
Different memory management strategies: arena, pool allocator, free list

## Application

Here are the objects that exist throughout the application:

* dinky closures (except in yack): unordered, fixed size
* dinky consts: unordered, fixed size
* preferences
* rooms: unordered, fixed size
* fonts: unordered, fixed size

## Room

* local threads: unordered, variable size
* temporary entities: unordered, variable size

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
* translations: unordered, variable size