#include "prop_detail.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 assert(prop_detail(255,120)==0 && prop_detail(255,60)==1 && prop_detail(255,8)==2);
 assert(prop_detail(0,81)==0 && prop_detail(0,79)==1);
 assert(prop_detail(1,111)==1 && prop_detail(1,113)==0);
 assert(prop_detail(1,41)==1 && prop_detail(1,39)==2);
 assert(prop_detail(2,55)==2 && prop_detail(2,57)==1);
 puts("PASS projected-size LOD thresholds and hysteresis");
}
