"""Read-only public Azure retail prices. No subscription or provisioning."""
import urllib.parse, urllib.request, json
for service,expr in [
    ("Virtual Machines","armSkuName eq 'Standard_B1ms'"),
    ("Storage","meterName eq 'E4 LRS Disk'"),
    ("Azure Database for PostgreSQL","contains(meterName,'B1ms')"),
    ("Azure Container Apps","priceType eq 'Consumption'")]:
    query=f"armRegionName eq 'eastus' and serviceName eq '{service}' and priceType eq 'Consumption' and {expr}"
    url="https://prices.azure.com/api/retail/prices?"+urllib.parse.urlencode({"$filter":query})
    for item in json.load(urllib.request.urlopen(url,timeout=20))["Items"]:
        if any(x in str(item) for x in ["Windows","Spot","Low Priority"]):continue
        print(service,item["productName"],item["meterName"],item["retailPrice"],item["unitOfMeasure"])
