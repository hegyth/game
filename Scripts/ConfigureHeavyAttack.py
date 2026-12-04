import unreal
asset = unreal.load_asset('/Game/Abilities/DA_VelrathSharedStartup')
light = unreal.load_class(None, '/Script/VELRATH.VelrathLightAttackAbility')
heavy = unreal.load_class(None, '/Script/VELRATH.VelrathHeavyAttackAbility')
assert asset and light and heavy
existing = list(asset.get_editor_property('granted_abilities'))
assert existing == [light] or existing == [light, heavy], 'Unexpected startup loadout; refusing replacement'
asset.set_editor_property('granted_abilities', [light, heavy])
assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
unreal.log('CMB-005: saved Light + Heavy startup Ability Set through Unreal Editor')
