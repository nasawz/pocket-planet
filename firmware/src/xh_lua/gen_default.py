import sys
d = open(sys.argv[1], 'rb').read()
print("/* Generated from default_app.lua by gen_default.py */\nstatic const unsigned char xh_default_app[] = {")
for i in range(0, len(d), 20): print("".join("%d," % b for b in d[i:i+20]))
print("};")
