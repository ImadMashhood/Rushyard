using UnrealBuildTool;
public class RushyardEditorTarget : TargetRules {
 public RushyardEditorTarget(TargetInfo target) : base(target) {
  Type=TargetType.Editor;
  DefaultBuildSettings=BuildSettingsVersion.Latest;
  IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
  ExtraModuleNames.Add("Rushyard");
 }
}
