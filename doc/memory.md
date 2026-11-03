# Memory Management

I found several lifetimes for the objects allocated in weird: `Application`, `Room`, `Frame`, `Local call`.
Different memory management strategies: arena, pool allocator, free list

## Application

Here are the objects that exist throughout the application:

* dinky closures
* preferences
* rooms
* fonts

## Room

* local threads
* temporary entities

## Frame

* debug strings

## Misc

* VM values
* frames of the callstack
* ngpack values
* compilation data
* audio
* emitters
* global threads
* buttons
* images