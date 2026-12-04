import os
results = []
for root, dirs, files in os.walk("."):
    for fn in files:
        if fn.endswith((".cpp", ".hpp", ".h", ".c", ".txt", ".md")):
            path = os.path.join(root, fn)
            try:
                with open(path, "r", encoding="utf-8", errors="ignore") as file:
                    for idx, line in enumerate(file, 1):
                        if "TOOL-E135" in line or "setScissor" in line or "fora" in line.lower():
                            results.append(path + ":" + str(idx) + ":" + line.strip())
            except Exception as e:
                pass
print("Found matches:", len(results))
with open("search_output.txt", "w", encoding="utf-8") as out:
    out.write("\n".join(results))

