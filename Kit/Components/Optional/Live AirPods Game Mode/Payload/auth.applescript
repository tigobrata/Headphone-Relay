on run argv
    if (count of argv) is not 4 then error "Unexpected options"
    if item 3 of argv is not in {"x", "true", "false"} or item 4 of argv is not in {"x", "true", "false"} then error "Invalid settings"
    set job to "@FIXED_POLICY@"
    if item 1 of argv is not equal to job then error "Unexpected policy"
    set action to item 2 of argv
    if action is "enable" then
        set question to "Allow windowed and background games to use Game Mode across this Mac? Live AirPods will request it when Live plays to AirPods and keep it while editing in Live."
    else if action is "undo" then
        set question to "Restore this Mac’s two previous Game Mode requirements and remove the Live AirPods Game Mode helper?"
    else
        error "Unknown action."
    end if
    set commandText to "/bin/sh -c " & (quoted form of job) & " game-prefs " & (quoted form of action) & " " & (quoted form of item 3 of argv) & " " & (quoted form of item 4 of argv)
    do shell script commandText with prompt question with administrator privileges
end run
