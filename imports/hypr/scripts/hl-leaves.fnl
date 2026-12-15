#!/usr/bin/env fennel
;; Print every live leaf of Hyprland's Lua API.
;;
;; This asks the running compositor to walk its own `hl` table through
;; `hyprctl repl`, so plugin namespaces and version-specific functions are
;; included automatically instead of being maintained in a separate list.

(local lua-source
       (table.concat
        ["local out,seen={},{}"
         "local function walk(p,v,d)"
         "  if d>16 then return end"
         "  if type(v)==\"table\" then"
         "    if seen[v] then out[#out+1]=p..\" <cycle>\" return end"
         "    seen[v]=true"
         "    local keys={} for k in pairs(v) do keys[#keys+1]=k end"
         "    table.sort(keys,function(a,b) return tostring(a)<tostring(b) end)"
         "    if #keys==0 then out[#out+1]=p..\" {}\" end"
         "    for _,k in ipairs(keys) do walk(p..\".\"..tostring(k),v[k],d+1) end"
         "  else"
         "    out[#out+1]=p..\" <\"..type(v)..\">\""
         "  end"
         "end"
         "walk(\"hl\",hl,0)"
         "return table.concat(out,\"\\n\")"]
        "\n"))

(fn fail [message]
  (io.stderr:write (.. "hl-leaves: " message "\n"))
  (os.exit 1))

(fn main []
  (local pipe (io.popen (.. "hyprctl repl '" lua-source "'") "r"))
  (when (not pipe)
    (fail "could not run hyprctl"))
  (local output (pipe:read "*a"))
  (local ok (pipe:close))
  (when (not ok)
    (fail (.. "hyprctl repl failed"
              (if (and output (not= output "")) (.. ":\n" output) ""))))
  (local trimmed (string.gsub output "\n$" ""))
  (print trimmed))

(main)
