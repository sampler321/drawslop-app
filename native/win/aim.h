// How long the brushes may keep the chip busy in one picture.
#pragma once
/// one: how long the screen shows a picture, in ms; idle: what every picture needs besides. A screen that shows 144 pictures a second is over with one before the 9 ms of a 60 Hz screen are. What every picture
/// needs has to fit in as well: where the two do not fit in one turn of the screen the picture takes two or three, and gets the work of just so many, and not a little more: that cost one more turn.
static float paintMs(double one,double idle){if(one>16)return 9;for(int k=1;k<4;k++){const double room=one*(k-.1)-idle;if(room>=3)return(float)std::min({k==1?one*.54:9.,room,9.});}return 9;}
