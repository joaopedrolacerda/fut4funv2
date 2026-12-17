import re,sys,csv,pathlib
def linear(s):
    x=int(s,16)/255
    return x/12.92 if x <= .04045 else ((x+.055)/1.055)**2.4
def color(s):
    return "(R=%.7f,G=%.7f,B=%.7f,A=1.0)" % tuple(linear(s[i:i+2]) for i in [0,2,4])
rows = re.findall(r'\["([^"]+)","([0-9a-f]{6})","([0-9a-f]{6})","([0-9a-f]{6})"\]', (pathlib.Path(sys.argv[1])/'arena.gd').read_text(encoding='utf-8'))
assert len(rows)==12
with pathlib.Path(__file__).with_name('DT_Roster.csv').open('w',encoding='utf-8',newline='') as f:
    out=csv.writer(f)
    out.writerow(['Name','DisplayName','Skin','Hair','Accent'])
    for i,(name,*palette) in enumerate(rows):
        out.writerow([i,name,*map(color,palette)])
