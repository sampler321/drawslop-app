// The endings of files that the app takes when they are dropped on it or opened from outside, for Windows and Linux: all that take_file() in src/past.blood knows what to do with.
// Each had a list of its own, and what was missing there did nothing: a font and a palette on Windows, a photo from a phone on Linux. native/hosts_check.sh looks whether one is missing.
#pragma once
static const char*const KINDS[]={"slop","svg","ai","abr","slopbrush","brush","brushset","brushlibrary","ttf","otf","ttc","otc","ase","aco","act","gpl","swatches","hex","pal","png","jpg","jpeg","bmp","tif","tiff","jfif","gif","webp","heic","heif","avif"};
