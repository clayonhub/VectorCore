export async function chunks(file: File) {
  if (file.size > 512 * 1024) throw Error("Choose a file under 512 KiB");
  let text = "";
  if (/\.txt$/i.test(file.name)) {
    text = new TextDecoder("utf-8", { fatal: true }).decode(
      await file.arrayBuffer(),
    );
    if (text.includes("\0")) throw Error("Expected plain UTF-8");
  } else if (/\.pdf$/i.test(file.name)) {
    const pdf = await import("pdfjs-dist");
    pdf.GlobalWorkerOptions.workerSrc = (
      await import("pdfjs-dist/build/pdf.worker.min.mjs?url")
    ).default;
    const data = new Uint8Array(await file.arrayBuffer());
    if (String.fromCharCode(...data.slice(0, 5)) !== "%PDF-")
      throw Error("Invalid PDF");
    const task = pdf.getDocument({
      data,
      isEvalSupported: false,
      stopAtErrors: true,
      useSystemFonts: false,
      disableFontFace: true,
    });
    const timer = setTimeout(() => task.destroy(), 8000);
    try {
      const doc = await task.promise;
      if (doc.numPages > 12) throw Error("12 page limit");
      for (let i = 1; i <= doc.numPages; i++) {
        const page = await doc.getPage(i);
        const content = await page.getTextContent();
        text +=
          content.items.map((x) => ("str" in x ? x.str : "")).join(" ") + " ";
        if (text.length > 9600) throw Error("9,600 character limit");
      }
    } finally {
      clearTimeout(timer);
      await task.destroy();
    }
  } else throw Error("TXT or PDF only");
  text = text.replace(/\s+/g, " ").trim();
  if (!text || text.length > 9600)
    throw Error("Expected 1 to 9,600 readable characters");
  return text.match(/.{1,600}/gu)!;
}
