"""The fallen tower breaks two thirds up: a first run without the break gives its poses, the second crushes two storeys as it leans over."""
import json, os
from run import go
from north import SW, at, base

os.makedirs('f', exist_ok=True)
common = dict(base, B=at('terrace', SW['terrace']), knee=[12, 13], kneef=.3)
go([dict(common, secs=11, name='pre')], 'f')
go([dict(common, secs=45, name='foldlow', ref='f/pre.npz', crushat=17, crush=[[12, 12, 45, 2], [13, 13, 45, -2]])], 'f')
