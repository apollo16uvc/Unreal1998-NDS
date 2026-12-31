"""Compare the R126 traversal fixture in two extracted source trees.
Run from the built R127 root with the earlier source root as argument.
Both executables read the same R127 packed maps and navigation targets.
"""
from pathlib import Path
import subprocess, sys, tempfile

# Run the same fixture on the older engine without using its path solver to
# select destinations. Only the R127 runtime has transient steering state.
text = Path('tests/navigation126.c').read_text()
headers = text[:text.index('static void graph_check')]
body = text[text.index('static void blind_routes'):text.index('int main(void)')]
body = body.replace('assert(hop>=0 && x*x+z*z<=41*41 && abs(s->position[1]-goal[1])<=20);',
    '''printf("%u,%u,%d,%d,%d,%d\\n",slot,ny_nodes[n],hop,
              (int)sqrt((double)x*x+(double)z*z),abs(s->position[1]-goal[1]),
              x*x+z*z<=41*41 && abs(s->position[1]-goal[1])<=20);''')
body = body[:body.index('    printf("PASS')]+body[body.index('    campaign_release'):]
main = 'int main(void){blind_routes(714,80,14);blind_routes(880,450,5);}\n'
sources = 'map_file scene player movers combat dispersion campaign save_game'.split()
print('engine,pawn,goal,first_hop,horizontal_error,vertical_error,arrived')
with tempfile.TemporaryDirectory(dir='build') as d:
    src = Path(d)/'compare.c'
    exe = Path(d)/'routes'
    for label,root in [('R124',Path(sys.argv[1])),('R127',Path('.'))]:
        fixture = body
        if label=='R124':
            fixture = fixture.replace('c.steering[listener]=(EnemySteering){0};','')
        src.write_text(headers+fixture+main)
        subprocess.run(['cc','-std=c11','-O1','-I'+str(root/'source'),'-Isource',src,
                        *(root/'source'/(k+'.c') for k in sources),'-lm','-o',exe],check=True)
        for line in subprocess.check_output([exe],text=True).splitlines():
            print(label+','+line)
