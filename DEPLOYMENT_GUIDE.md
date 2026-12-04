# Deployment and rollback

## Local

Use Docker Engine with Compose v2 and Linux containers. Start in the repository root. The initial build needs a network connection for packages, generated tools and model weights. Ports 5173 and 8080 bind to loopback. Use http://localhost:5173 so that the configured browser origin matches. In Windows with Docker installed only in WSL, run the commands inside the Docker-enabled distribution.

```sh
docker compose up --build
# From another terminal
docker compose ps
curl http://localhost:8080/ready
docker compose down
docker compose -f docker-compose.yml -f docker-compose.distributed.yml up --build
```

If the second service tries to pull the local node tag on a clean machine, first run docker compose build node. Use the same pair of -f arguments for distributed ps and down. The project names vectorcore and vectorcore2 deliberately use separate volumes. Down retains data. Never add -v unless you intend to delete all project data. Back up each stopped storage directory and PostgreSQL together. Rehearse restoring them in a separate project. Pin image digests and restore the matching version if a change fails.

## Azure scope and pricing checks

This is a deployment plan and operator checklist. No resources were provisioned. It is not a validated cloud deployment. Use a disposable resource group and synthetic data only. Conditional reference region is East US. The [student offer](https://azure.microsoft.com/en-us/free/students/) describes a USD 100 credit subject to eligibility. Actual remaining credit, SKU restrictions, provider registration and subscription-specific allowed regions require a signed-in subscription. Check the [regional catalog](https://azure.microsoft.com/en-us/explore/global-infrastructure/products-by-region/) and [CLI SKU restrictions](https://learn.microsoft.com/en-us/cli/azure/vm#az-vm-list-skus) before committing to a region. Run these read-only checks with the intended subscription selected.

```sh
az account show
az account list-locations -o table
az vm list-skus -l eastus --size Standard_B1ms --all -o table
az vm list-usage -l eastus -o table
az provider show -n Microsoft.App --query "resourceTypes[?resourceType=='managedEnvironments'].locations"
az provider show -n Microsoft.Web --query "resourceTypes[?resourceType=='staticSites'].locations"
python3 deploy/azure/prices.py
```

Stop if student policy, regional availability or family quota fails. Reprice a permitted region. Verify available Static Web Apps regions independently. The frontend can be hosted separately. The pricing script queries the [Microsoft retail API](https://learn.microsoft.com/en-us/rest/api/cost-management/retail-prices/azure-retail-prices) without credentials. A price row does not prove capacity.

### Monthly planning model

USD public retail observations for East US on the build date. Assumptions are Linux B1ms at 0.0207/hour per running node, one E4 Standard SSD OS disk and one E4 data disk at 2.40 per disk-month per VM. Verify actual OS image size fits 32 GiB. PostgreSQL runs on the first VM within the same budget. These machines are candidates for small bounded samples only. Benchmark under their CPU credit and memory limits.

| Profile | VM hours per node | VM compute | Persistent disks | Base total |
|---|---:|---:|---:|---:|
| One-node scheduled demo | 20 | 0.41 | 4.80 | 5.21 |
| Two-node scheduled demo | 20 | 0.83 | 9.60 | 10.43 |
| One-node always available | 730 | 15.11 | 4.80 | 19.91 |
| Two-node always available | 730 | 30.22 | 9.60 | 39.82 |

A deallocated VM incurs disk charges. Guest shutdown alone may keep compute billable. The scheduled profile is unavailable outside demonstrations. Do not assume the annual student credit covers continuous availability.

- API at 0.5 vCPU and 1 GiB plus embedding at 1 vCPU and 2 GiB for 20 active hours use 108000 vCPU-seconds and 216000 GiB-seconds. [Container Apps Consumption](https://azure.microsoft.com/en-us/pricing/details/container-apps/) lists monthly grants of 180000 vCPU-seconds, 360000 GiB-seconds and two million requests. Assuming unused grants and modest traffic, estimate zero additional compute and inference. Without grants these active resources cost about 3.24 at 0.000024 per vCPU-second and 0.000003 per GiB-second, plus requests at 0.40 per million. Set minimum replicas to zero. Idle allocation and cold starts can still consume credits.
- Assume zero incremental PostgreSQL license and separate database charges, Static Web Apps Free if eligible, no ACR by using an existing accessible registry and no paid monitoring. Publishing images to any registry requires owner approval. A private ACR, managed PostgreSQL or dedicated networking changes this estimate.
- Allow an illustrative extra 1?5/month for light traffic, disk operations, logs and backups. This is a planning allowance, not an Azure quote or ceiling. Verify [bandwidth](https://azure.microsoft.com/en-us/pricing/details/bandwidth/), [managed disks](https://azure.microsoft.com/en-us/pricing/details/managed-disks/), public IP, outbound connectivity, DNS, logging, registry and backup line items in the [calculator](https://azure.microsoft.com/en-us/pricing/calculator/). NAT Gateway, Bastion and private endpoints can exceed this allowance independently. Do not enable them without explicit repricing. Budget alerts alone do not stop spending.

### Operator sequence after authorization

1. Record the approved subscription, region, resource group, monthly ceiling and teardown date. Configure cost alerts and review any subscription spending limit. Build and test locally. Assign immutable release tags to vectorcore-node:local, vectorcore-api:latest and vectorcore-embed:latest. Push only approved images to an authorized registry. Record their digests. Never include .env in an image.
2. Create a dedicated virtual network with a VM subnet and a separate Container Apps infrastructure subnet per [Microsoft networking requirements](https://learn.microsoft.com/en-us/azure/container-apps/networking). Plan outbound image access explicitly. Use private fixed VM addresses. Restrict TCP 50051 and 5432 to the trusted environment subnet using network security groups. Block public access. Use an approved private administration channel. This code uses plaintext gRPC internally. Require an isolated trusted network and additional protected transport before handling sensitive data.
3. Provision one Linux VM for the first profile or two for the distributed profile. Attach a dedicated [managed data disk](https://learn.microsoft.com/en-us/azure/virtual-machines/disks-types) to each. Identify the empty disk by its Azure LUN and serial. Only format newly provisioned empty disks after verification. Mount ext4 by UUID at /srv/vectorcore with host write caching disabled and make Docker startup depend on that mount. Verify with findmnt. Never allow fallback to an empty mount point. [Container Apps Azure Files mounts](https://learn.microsoft.com/en-us/azure/container-apps/storage-mounts) require separate semantic validation and are excluded from this plan.
4. Install Docker and Compose. Create /srv/vectorcore/node owned by UID 10001 and /srv/vectorcore/accounts on host zero owned by UID 70 for the chosen PostgreSQL Alpine image. Verify UIDs against the pinned image. Run python3 deploy/azure/verify_disk.py /srv/vectorcore/node as UID 10001. This tests locking and sync interfaces only. Use secrets supplied outside the repository. Set NODE_IMAGE to the immutable digest, PRIVATE_IP to each VM's private address and PG_PASSWORD to a fresh strong password on host zero. Run docker compose -f deploy/azure/storage.compose.yml --profile accounts up -d --wait on host zero. Omit --profile accounts on host one. Create a dedicated PostgreSQL database and login with schema creation rights for the embedded migration. Configure validated TLS for PostgreSQL before external use.
5. Before admitting users, use a private test client on disposable data to verify a normal restart, SIGKILL after acknowledged writes, an interrupted snapshot, VM reboot, disk reattachment and restoration to a separate machine. Compare exact IDs and metadata against an external manifest. Confirm a second writer is refused. Block rollout if any acknowledged record disappears. These Azure-specific checks have not been executed.
6. Create a Consumption Container Apps environment on the designated subnet. Deploy the encoder with internal HTTP ingress on port 8000, min 0 and max 1. Probe /health. Deploy the gateway with HTTPS-only ingress targeting 8080, min 0 and max 1, liveness /health and readiness /ready. Set NODES to the first private IP followed by :50051, or both endpoints comma-separated in permanent order. Set EMBED_URL to the encoder internal HTTPS URL without a trailing slash. Configure DATABASE_URL and BOOTSTRAP as secret references. Use a URL-encoded database password and validated certificate chain. BOOTSTRAP holds comma-separated username=token entries. Generate distinct high-entropy tokens. Never deploy the example keys. Allow for cold starts exceeding the gateway deadline.
7. Build the frontend with VITE_API set to the public HTTPS API origin. Copy ARCHITECTURE.md, VECTORCORE_HANDBOOK.md and docs/openapi.json into frontend/public before npm ci and npm run build in frontend. Deploy dist to Static Web Apps. Configure .mjs as application/javascript and .md as text/plain. Set ORIGIN to the exact frontend HTTPS origin without a trailing slash. The browser only preloads a demo key on localhost. Supply a separate limited demo account directly to each tester.
8. Verify anonymously accessible health, rejected invalid keys, two-user isolation, sample upload and exact/ANN agreement on known records. Confirm no storage port is internet-reachable. Keep sample size small, monitor disk growth and enforce an external gateway policy for abuse before broader access. Do not run the local k6 script against the public endpoint.

### Rollback and teardown

Quiesce writes and record all volume and image versions. Back up PostgreSQL and every shard together. To roll back a stateless change, route traffic to a known compatible revision and restore the previous static build. Avoid overlapping write-enabled gateway revisions. For storage stop the current process, verify format compatibility and start the last tested image with the same mount and placement. Restore a synchronized backup if the format changed. Replay checks and tenant tests before reopening traffic.

After the demo disable external ingress, export any required data and deallocate the VMs. For final teardown inventory resources with az resource list -g GROUP -o table. After confirming the group contains only this demo and backups are safe, delete that dedicated group through the portal. Verify disks, snapshots, addresses, log workspaces, registry images, DNS and any resources outside the group separately. Revoke tokens and review subsequent cost reports.
