using UnrealBuildTool;
public class RushyardTarget : TargetRules {
 public RushyardTarget(TargetInfo target) : base(target) {
  Type=TargetType.Game;
  DefaultBuildSettings=BuildSettingsVersion.Latest;
  IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
  ExtraModuleNames.Add("Rushyard");
 }
}
