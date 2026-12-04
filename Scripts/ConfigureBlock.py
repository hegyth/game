import unreal
asset = unreal.load_asset('/Game/Abilities/DA_VelrathSharedStartup')
block = unreal.load_class(None, '/Script/VELRATH.VelrathBlockAbility')
assert asset and block
existing = list(asset.get_editor_property('granted_abilities'))
if block not in existing:
    asset.set_editor_property('granted_abilities', existing + [block])
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
unreal.log('CMB-012: Block startup grant saved through Unreal Editor')
