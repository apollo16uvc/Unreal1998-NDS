#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef struct {const unsigned short *data; unsigned short words,vertices;} CharacterStream;
#include "enemy_budget.h"

static const EnemyRequest brute={brute_lods,0,438,622,0};
static const EnemyRequest skaarj={skaarj_lods,0,676,982,0};
static const EnemyRequest manta={manta_lods,0,269,427,0};
static const EnemyRequest tentacle={tentacle_lods,0,196,276,0};
static const EnemyRequest fish={NULL,0,22,44,0};

/* Independently count the geometry the DS will receive and bound each
 * pose lookup for both positive strips and negative triangle lists. */
static void check_stream(EnemyRequest r,unsigned stride){
    for(unsigned tier=0;tier<ENEMY_MINIMUM;tier++){
        const EnemyMesh *m=r.levels+tier;
        const CharacterStream *s=&m->stream;
        unsigned i=0,faces=0,points=0;
        while(i<s->words){
            assert(i+2<=s->words);
            i++; /* texture and flags */
            int n=(int16_t)s->data[i++];
            assert(n>=3 || (n<=-3 && !(n%3)));
            faces+=n>0?n-2:-n/3;
            if(n<0)n=-n;
            points+=n;
            assert(i+2*n<=s->words);
            for(int j=0;j<n;j++,i+=2)assert(s->data[i]<stride);
        }
        assert(i==s->words && faces==m->faces && points==s->vertices);
        if(tier==ENEMY_MINIMUM-1)assert(faces==r.faces && points<=r.vertices);
        else assert(faces<r.faces && points<r.vertices);
        r.faces=faces;r.vertices=points;
    }
}

static unsigned rng=108;
static unsigned sample(unsigned max){
    rng=rng*1664525u+1013904223u;
    return (rng>>8)%max;
}
static void sweep(void){
    const EnemyRequest types[]={brute,skaarj,manta,tentacle,fish};
    for(unsigned test=0;test<50000;test++){
        EnemyRequest q[16];
        unsigned count=sample(17),budget=sample(2049),vertices=sample(6145);
        unsigned loan=sample(677),upgrade=sample(677);
        unsigned pickups=sample(budget+1)/4,points=sample(vertices+1)/4;
        unsigned min_p=pickups,min_v=points;
        for(unsigned j=0;j<count;j++){
            q[j]=types[sample(5)];
            min_p+=q[j].levels?q[j].levels[ENEMY_MINIMUM-1].faces:q[j].faces;
            min_v+=q[j].levels?q[j].levels[ENEMY_MINIMUM-1].stream.vertices:q[j].vertices;
        }
        unsigned saved=enemy_allocate(q,count,budget,vertices,loan,upgrade,pickups,points);
        unsigned p=pickups,v=points,full=0;
        for(unsigned j=0;j<count;j++){
            if(q[j].level==ENEMY_SKIP){
                assert(min_p>budget+loan || min_v>vertices+3*loan);
                continue;
            }
            p+=q[j].faces;v+=q[j].vertices;
            unsigned k=0;
            while(k<5 && types[k].levels!=q[j].levels)k++;
            assert(k<5);
            full+=types[k].faces;
            if(!q[j].level){
                assert(q[j].faces==types[k].faces && q[j].vertices==types[k].vertices);
            }else{
                assert(q[j].levels && q[j].level<=ENEMY_MINIMUM);
                const EnemyMesh *m=q[j].levels+q[j].level-1;
                assert(q[j].faces==m->faces && q[j].vertices==m->stream.vertices);
            }
        }
        assert(p<=budget+loan && v<=vertices+3*loan);
        assert(p-pickups+saved==full);
    }
}
int main(void){
    (void)model_outside;
    check_stream(brute,233);check_stream(manta,135);
    check_stream(tentacle,100);check_stream(skaarj,384);
    EnemyRequest pair[]={brute,brute};
    assert(enemy_allocate(pair,2,176,240,0,0,0,0)==700);
    assert(pair[0].level==ENEMY_MINIMUM && pair[1].level==ENEMY_MINIMUM);
    EnemyRequest both[]={skaarj,skaarj};
    enemy_allocate(both,2,676,982,0,0,0,0);
    assert(both[0].level==ENEMY_COMPACT && both[1].level==ENEMY_COMPACT);
    EnemyRequest r=brute;
    enemy_allocate(&r,1,87,120,0,0,0,0);assert(r.level==ENEMY_SKIP);
    enemy_allocate(&r,1,88,119,0,0,0,0);assert(r.level==ENEMY_SKIP);
    enemy_allocate(&r,1,64,80,40,0,16,80);assert(r.level==ENEMY_MINIMUM);
    /* R108 minimums stay feasible even with no room for extra UV seams. */
    EnemyRequest tight[]={brute,manta,tentacle,skaarj};
    enemy_allocate(tight,4,88+128+40+226,120+216+58+346,0,0,0,0);
    for(unsigned i=0;i<4;i++)assert(tight[i].level!=ENEMY_SKIP);
    EnemyRequest seams[]={brute,brute};
    unsigned v=brute_lods[ENEMY_LOW-1].stream.vertices;
    enemy_allocate(seams,2,176,2*v,0,0,0,0);
    assert(seams[0].level==ENEMY_LOW && seams[1].level==ENEMY_LOW);
    EnemyRequest balanced[]={brute,brute};
    enemy_allocate(balanced,2,320,500,0,0,0,0);
    assert(balanced[0].level==ENEMY_COMPACT && balanced[1].level==ENEMY_COMPACT);
    for(int tier=ENEMY_MEDIUM;tier<=ENEMY_LOW;tier++){
        r=brute;
        const EnemyMesh *m=brute_lods+tier-1;
        enemy_allocate(&r,1,m->faces,m->stream.vertices,0,0,0,0);
        assert(r.level==tier);
    }
    EnemyRequest mixed[]={brute,fish};
    enemy_allocate(mixed,2,460,666,0,0,0,0);
    assert(mixed[0].level==ENEMY_FULL && mixed[1].level==ENEMY_FULL);
    sweep();
    puts("Enemy streams, exact limits, pickup reservations and 50000 mixed budgets passed");
}
