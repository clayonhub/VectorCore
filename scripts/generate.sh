set -eu
go install google.golang.org/protobuf/cmd/protoc-gen-go@v1.36.6
go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.5.1
PATH="$(go env GOPATH)/bin:$PATH" protoc -Iproto --go_out=gateway --go_opt=module=vectorcore --go-grpc_out=gateway --go-grpc_opt=module=vectorcore proto/vector.proto
