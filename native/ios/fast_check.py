#!/usr/bin/env python3
"""fast_check.py : the short way to paint dabs (dab.h) is only taken while it was made for the shared shader as it is now. It once stopped fitting without anybody noticing, and every stroke on
the Mac and the iPad took the long way for three versions. Fails when it does not fit: change dab.h along with the shader, then FAST_OF or MIX_OF there."""
import re, sys, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
s = open(os.path.join(R, 'shaders.hlsl.h')).read(); d = open(os.path.join(R, 'ios/dab.h')).read()
i = s.index('HLSL_DAB = ') + len('HLSL_DAB = '); t = ''
while (m := re.compile(r'\s*(?://[^\n]*\n\s*)*R"X\((.*?)\)X"', re.S).match(s, i)): t += m[1]; i = m.end()
s = t
def h(t, a, b):
    v = 2166136261
    for c in t[t.index(a):t.index(b)].encode(): v = (v ^ c) * 16777619 & 0xffffffff
    return v
bad = 0
for name, now in (('FAST_OF', h(s, 'DP vsdab(', 'struct CP{')), ('MIX_OF', h(s + '$', 'DP vsmix(', '$'))):
    want = int(re.search(name + r'=(\d+)u', d)[1])
    if want != now: bad = 1; print(f'native/ios/dab.h: {name} is {want}, the shader is {now}: dabs would take the long way on the Mac and the iPad')
if not bad: print('the short way to paint dabs fits the shader')
sys.exit(bad)
