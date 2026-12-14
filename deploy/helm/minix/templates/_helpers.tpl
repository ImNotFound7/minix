{{/* Labels for one component. Usage: include "minix.labels" (list . "minix-engine") */}}
{{- define "minix.labels" -}}
app.kubernetes.io/name: {{ index . 1 }}
app.kubernetes.io/part-of: minix
app.kubernetes.io/managed-by: {{ (index . 0).Release.Service }}
{{- end }}

{{- define "minix.selector" -}}
app.kubernetes.io/name: {{ . }}
{{- end }}
