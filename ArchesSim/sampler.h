#pragma once
#include <cstring>

// The Metal shaders read only part of each 2048 x 1536 RGBA layer.
// Keep the horizon bands, stone surfaces and foreground. Leave gaps in
// the arch layer for the procedural material at the base of the arch.
namespace sampler {
constexpr int width=2048, height=1536, bytes=width*height*4;
inline bool keep(int layer,int col,int row){
    float x=float(col)/width,y=float(row)/height;
    switch(layer) {
      case 0: return y>.38f && y<.55f;
      case 1: return y>.4f && y<.51f;
      case 2:
        if(col<775 && row>=750 && row<935)return false;
        if(col>=930 && col<1010 && row>=877 && row<995)return false;
        return (x>.285f && x<.76f && y>.13f && y<.78f) ||
               (x>.34f && x<.65f && y>.78f);
      case 3: return x>.62f && y>.36f && y<.82f;
      case 4: return y>.70f;
      default: return false;
    }
}
inline void trim(unsigned char *data,int layer){
    for(int row=0;row<height;row++)for(int col=0;col<width;col++)
        if(!keep(layer,col,row))std::memset(data+(width*row+col)*4,0,4);
}
} // namespace sampler
