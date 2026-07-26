# Day 1: Exploring ELF and Project Setup

## What did I learn?
Today we set up the foundation for `systems-lab`. We established a 6-stage progressive roadmap for `tiny-loader` (which will be a complete reconstruction of Linux process execution) and laid out the directory structure.
We also learned that starting with execution is a huge leap; breaking it down into an "ELF Explorer" and then basic "Memory Mapping" makes the transition much smoother and provides deep insights.

## What surprised me?
The mindset shift from "building a loader" to "reconstructing Linux process execution from first principles" completely changes the way I approach the problem. It turns an implementation exercise into a research project.

## What broke?
Nothing yet! We just initialized the project.

## What Linux behavior did I discover?
(We will discover more as we write `tiny-readelf`!)

## What questions remain?
- How exactly are section headers different from program headers in practice when executing an ELF? (We will explore this in Stage 0).
