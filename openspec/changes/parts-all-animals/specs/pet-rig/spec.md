# Spec Delta

## REMOVED Requirements

### Requirement: Coexistence with whole-pose animals
**Reason**: Every shipped animal now has a part set and is drawn by the rig; the whole-pose sprite path (PNG decode, LittleFS, the magenta key) is removed.
**Migration**: None. New animals are added as parts animals (cut config, descriptor with `parts`, registry entry).
