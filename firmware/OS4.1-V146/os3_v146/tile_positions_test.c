#include <stdint.h>
#include <assert.h>
#define PFX ""
#include "../os2_v35/tiles.h"
#include "tile_positions.h"
int main(void){
    _Static_assert(sizeof(tile_index)==sizeof(tile_xy)/sizeof(tile_xy[0]), "tile count");
    for(unsigned i=0;i<sizeof(tile_index);i++){
        assert(tile_index[i]<sizeof(tile_positions)/sizeof(tile_positions[0]));
        for(int j=0;j<2;j++) assert(tile_positions[tile_index[i]][j]==tile_xy[i][j]);
    }
}
