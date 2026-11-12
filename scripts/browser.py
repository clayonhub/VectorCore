from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread
from functools import partial
from playwright.sync_api import sync_playwright
import sys,uuid

if "--served" not in sys.argv:
    server=ThreadingHTTPServer(("127.0.0.1",5173),partial(SimpleHTTPRequestHandler,directory="frontend/dist"))
    Thread(target=server.serve_forever,daemon=True).start()
with sync_playwright() as p:
    browser=p.chromium.launch(channel="msedge" if sys.platform=="win32" else None)
    page=browser.new_page()
    page.set_default_timeout(8000)
    page.on("console",lambda m: print(m.text) if m.type=="error" else None)
    page.on("pageerror",lambda err: print(err))
    page.goto("http://localhost:5173")
    page.get_by_text("Open playground").click()
    name="browser"+uuid.uuid4().hex
    page.get_by_label("Collection").fill(name)
    page.get_by_text("Index sample").click()
    page.get_by_text("Indexed 5").wait_for()
    page.locator("input[type=file]").set_input_files(dict(name="notes.txt",mimeType="text/plain",buffer=b"Recovery uses snapshots"))
    page.get_by_text("Indexed 1").wait_for()
    fixture=browser.new_page()
    fixture.set_content("<p>Durable writes need a log.</p>")
    pdf=fixture.pdf()
    fixture.close()
    page.locator("input[type=file]").set_input_files(dict(name="recovery.pdf",mimeType="application/pdf",buffer=pdf))
    page.wait_for_function("() => !document.body.innerText.includes('Working')")
    print(page.get_by_role("status").inner_text(),flush=True)
    page.get_by_text("Compare",exact=True).click()
    page.get_by_text("Overlap",exact=False).wait_for()
    page.get_by_role("button",name="Dashboard").click()
    page.get_by_text("7 vectors",exact=False).wait_for()
    page.set_viewport_size({"width":390,"height":800})
    assert page.evaluate("document.documentElement.scrollWidth<=390")
    page.request.delete("http://localhost:8080/collections/"+name,headers={"Authorization":"Bearer vectorcore-local-demo-key"})
    browser.close()
if "--served" not in sys.argv:
    server.shutdown()
