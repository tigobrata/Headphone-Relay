# Accept the two Core Audio Bluetooth messages. Emit only wall time and milliseconds.
{
  line=tolower($0)
  if (match(line, /(in ear-latency change.*latency|device in ear delay)[[:space:]]+[0-9]+[[:space:]]*msec/)) {
    value=substr(line,RSTART,RLENGTH)
    sub(/^.*(latency|delay)[[:space:]]+/,"",value)
    sub(/[[:space:]]*msec$/,"",value)
    if (value ~ /^[0-9]+$/ && value>0 && value+0<5000 && $1 ~ /^[0-9-]+$/ && $2 ~ /^[0-9:.]+$/) {
      print $1,substr($2,1,12)," Bluetooth in-ear delay ",value,"ms"
      readings++
    }
  }
}
END {if (!readings) print "No new Bluetooth delay event was available in this interval."}
